// The pages of Crumpet Backup. Each is a heading, a few words and a list, so arrows and OK are
// enough, and touch and a mouse press the lines themselves. Upright, as on a phone, the words are
// over the list and not beside it.
import QtQuick
import "../ui"

Window {
    id: window
    title: qsTr("Backup")
    visible: true
    visibility: backup.edition === "desk" ? Window.AutomaticVisibility : Window.FullScreen
    color: Look.ground
    width: backup.edition === "desk" ? 1120 : 1920
    height: backup.edition === "desk" ? 700 : 1080
    readonly property bool upright: height > width
    Binding {
        target: Look
        property: "lines"
        value: window.upright ? window.width * 1.5 : Math.min(window.height, window.width * 9 / 16) * (backup.edition === "desk" ? 1.25 : 1)
    }

    readonly property var now: backup.state
    readonly property var drives: now.drives || []
    readonly property var drive: drives.find(one => one.id === now.drive) || null
    property string page: "start"
    property var trail: []              // the pages to go back to
    property string trouble: ""
    property bool waiting: false        // for an answer that takes a moment
    property string aim: "use"          // why a drive is chosen: to "use" it, or to put things "back" from it
    property var chosen: ({})           // the drive that is being looked at
    property var found: ({})            // what is on it
    property string code: ""
    property bool instead: false        // it takes the place of an old one, which still works until it is kept
    property var backups: []
    property var one: ({})              // the backup that is being looked at
    property var folders: []
    property var picked: ({})
    property bool started: false        // from here, so the result is shown when it ends

    // ---- words ---------------------------------------------------------------------------------

    /// What goes wrong, by what engine calls it.
    readonly property var errors: ({
        // A place on the network
        login: qsTr("The name or the password is not accepted there. If it was changed, connect the place again."),
        not_allowed: qsTr("This account may not write there. Choose another folder, or allow it on the network drive."),
        not_safe: qsTr("The connection there is not safe, so nothing was sent. The address has to begin with https:// and its certificate has to be valid."),
        no_way: qsTr("There is no answer. Is it on, is the address right, and is this device in the same network or online?"),
        address: qsTr("This is no address. Compare it with what the other device shows."),
        no_nextcloud: qsTr("There is no Nextcloud at this address."),
        limit: qsTr("What this provider allows in a day is used up. Try again tomorrow, or raise the limit with the provider."),
        clock: qsTr("The clock of this device is wrong, so the place turns it away. Connect to the internet and try again in a moment."),
        no_folder: qsTr("There is no folder or bucket with this name there."),
        other_key: qsTr("Another computer answers at this address than the one you connected, so nothing was sent. If it was set up anew, connect it again."),
        cannot_keep: qsTr("This device cannot keep the password safely, so the place was not connected."),
        usage: qsTr("That did not work. Try again, and restart the device if it goes on."),
        busy: qsTr("Something else is still going on. Try again when it is done."),
        not_there: qsTr("The drive is not plugged in."),
        read_only: qsTr("Nothing can be written to this drive. Some have a small switch for that, and some are at the end of their life."),
        in_use: qsTr("Another app is using this drive. Close it and try again."),
        cannot_open: qsTr("This drive cannot be opened. It may be empty, broken or made for another kind of device."),
        cannot: qsTr("That did not work. Try again, and restart the device if it goes on."),
        failed: qsTr("That did not work. Try again, and restart the device if it goes on."),
        gone: qsTr("The backup cannot be found on this drive."),
        full: qsTr("The drive is full. Delete something else that is on it, or use a larger one."),
        damaged: qsTr("Some of what is on this drive cannot be read any more. The drive may be failing: use another one."),
        wrong_code: qsTr("This code does not open the backups on this drive."),
        now_open: qsTr("This drive was locked with a code, and now it opens without one. Somebody may have changed it. Start a new backup on it, or use another drive."),
        mistyped: qsTr("There is a wrong digit somewhere. Compare the code with your note."),
        needs_code: qsTr("This device does not know the code of this drive yet."),
        no_code: qsTr("This drive is used without a code."),
        no_drive: qsTr("Choose where first."),
        ask_first: qsTr("Choose what is saved first."),
        nothing_chosen: qsTr("Everything is turned off. Turn on at least one thing."),
        no_room: qsTr("There is not enough room on this device. Delete something, or put back only some folders."),
        cut_off: qsTr("It was cut off before anything was changed. Start it again."),
        stopped: qsTr("Stopped.")
    })
    /// Said before the first backup and before putting back, so that nobody erases a device counting on them.
    readonly property string notYet: qsTr("Settings of apps, saved games that apps keep, Wi-Fi networks and the apps themselves are not in it yet.")
    /// The same where it is no drive that could be plugged in.
    readonly property var farErrors: ({
        not_there: qsTr("This place is not connected any more."),
        gone: qsTr("The backup cannot be found there."),
        full: qsTr("There is no room left there. Delete something else, or get more room."),
        damaged: qsTr("Some of what is there is not as it was sent. Try again, and use another place if it goes on."),
        wrong_code: qsTr("This code does not open these backups."),
        needs_code: qsTr("This device does not know the code of these backups yet."),
        read_only: qsTr("Nothing can be written there.")
    })
    /// Whether it is on the network. Everything there has the number of its place, and maybe a folder.
    function isFar(id) { return !!id && (backup.places.some(one => one.id === id.split("/")[0] && one.kind !== "usb") || drives.some(one => one.id === id && one.far)) }
    function explain(answer, id) { return isFar(id) && farErrors[answer.error] || errors[answer.error] || errors.failed }
    function size(bytes) { return Qt.locale().formattedDataSize(bytes, bytes < 1e9 ? 0 : 1, Locale.DataSizeSIFormat) }
    function day(seconds) {
        const then = new Date(seconds * 1000), today = new Date()
        const time = then.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
        if (then.toDateString() === today.toDateString()) return qsTr("Today, %1").arg(time)
        today.setDate(today.getDate() - 1)
        if (then.toDateString() === today.toDateString()) return qsTr("Yesterday, %1").arg(time)
        return then.toLocaleDateString(Qt.locale(), Locale.LongFormat) + ", " + time
    }

    // ---- going about ---------------------------------------------------------------------------

    function open(name) { trail = [...trail, page]; turn(name) }
    function turn(name) {
        trouble = ""
        page = name
        if (name === "type") { digits.start(); digits.forceActiveFocus() } else { lines.forceActiveFocus(); lines.toFirst() }
    }
    function home() { code = ""; login = {}; trail = []; turn("start") }
    function back() {
        if (waiting) {
            if (!leavable) return
            asked += 1
            backup.leave()
            waiting = false
            if (page !== "shares" && page !== "key") login = {}
            return
        }
        if (page === "allow" || page === "shares" || page === "key") login = {}
        if (page === "busy") { if (toPutBack || !started) Qt.quit(); else home(); return }
        if (!trail.length) { Qt.quit(); return }
        const last = trail[trail.length - 1]
        trail = trail.slice(0, -1)
        turn(last)
    }
    property int asked: 0
    /// Waiting for a server can take a minute, and nothing is lost by leaving.
    property bool leavable: false
    function ask(command, input, done) {
        const number = ++asked
        waiting = true
        leavable = ["nextcloud", "nas", "computer", "storage", "devices"].includes(command[0])
        trouble = ""
        if (leavable) patience.forceActiveFocus()
        const network = ["nextcloud", "nas", "computer", "storage"].includes(command[0])
        backup.ask(command, input, answer => {
            if (number !== asked) return
            waiting = digits.checking = false
            if (answer.error) { trouble = network && farErrors[answer.error] || explain(answer, chosen.id || now.drive); if (answer.error === "mistyped" || answer.error === "wrong_code") return; digits.typed = "" }
            else done(answer)
        })
    }
    /// In the background: the page "busy" shows how far it is.
    function begin(command) { ask(["begin", ...command], "", () => { code = ""; started = true; trail = []; turn("busy") }) }
    onNowChanged: {
        if (now.now && now.now.doing !== "short" && page === "start") { started = true; turn("busy") }
        else if (page === "busy" && !now.now && !waiting) ended.start()
        else ended.stop()
    }
    // Between being asked for and starting there is a moment in which nothing is going on.
    Timer { id: ended; interval: 2500; onTriggered: { if (window.now.now) return; window.home(); } }
    Binding { target: backup; property: "looking"; value: ["drives", "setup", "allow", "shares", "more", "key", "storage"].includes(window.page) }

    // ---- setting up ------------------------------------------------------------------------------

    property var items: []          // what can be saved: { id, name }
    property var sizes: ({})
    property var off: []            // the ids that are turned off
    property var suggested: null    // the drive that is filled in, and stays so when another one is plugged in
    property string codeOf: ""      // the drive whose code is shown
    property string every: "day"
    property bool coded: true
    property bool picked_: false    // the person chose the drive, and not we
    readonly property var kept: items.filter(item => off.indexOf(item.id) < 0)
    /// Known only when all of it was counted.
    readonly property real total: kept.every(item => counted(item.id)) ? kept.reduce((sum, item) => sum + sizes[item.id], 0) : 0
    readonly property var everies: ({ day: qsTr("Every day"), week: qsTr("Every week"), never: qsTr("Only when I press “Back up”") })
    // Not "in": a folder can be called "constructor".
    function counted(id) { return Object.prototype.hasOwnProperty.call(sizes, id) }
    /// The drive that is on the page: what the person chose, else what is in use, else the largest that was plugged in.
    readonly property var target: picked_ ? chosen : drive ? { id: drive.id, name: drive.name } : suggested
    readonly property bool far: !!target && isFar(target.id)
    function suggest() {
        if (!suggested)
            suggested = backup.places.reduce((best, one) => !best || one.size > best.size ? one : best, null)
    }
    Connections { target: backup; function onPlacesChanged() { window.suggest() } }
    readonly property bool sameDrive: !!drive && !!target && target.id === drive.id

    function called(item) {
        return item.name === "." ? qsTr("Files outside of folders") : item.name === ".local/share/fonts" ? qsTr("Fonts you added")
            : item.name === ".local/share/kpeoplevcard" ? qsTr("Contacts") : item.name
    }
    function prepare() {
        aim = "use"
        picked_ = false
        suggested = null
        suggest()
        ask(["offer"], "", answer => {
            items = answer.items
            every = answer.choice ? answer.choice.every : "day"
            off = answer.choice ? answer.choice.without : []
            sizes = {}
            open("setup")
            backup.ask(["sizes"], "", counted => sizes = counted.sizes || {})
        })
    }
    /// Only this writes down what was chosen, and nothing is saved before it.
    function choose(done) {
        ask(["choose", target.id], JSON.stringify({ without: off, every: every }), done)
    }
    function start_() { choose(() => begin(["now"])) }
    function pressed() {
        const plugged = target && backup.places.find(one => one.id === target.id)
        if (!kept.length) trouble = errors.nothing_chosen
        else if (!target) trouble = errors.no_drive
        else if (!plugged) trouble = errors.not_there
        else if (!sameDrive && plugged.size && total > plugged.size)
            mayNotFit(qsTr("What you chose is larger than this drive. You can turn something off, use a larger drive, or try it."), () => goOn(plugged))
        else goOn(plugged)
    }
    /// Only a guess: equal files are stored once, and some take less room than they say.
    function mayNotFit(text, run) {
        sheet.from = lines
        sheet.ask({ title: qsTr("This may not fit"), text: text, choices: [{ sign: "check", label: qsTr("Try it"), run: run }, { sign: "close", label: qsTr("Cancel") }] })
    }
    function goOn(plugged) {
        chosen = plugged
        picked_ = true
        ask(["peek", chosen.id], "", answer => {
            found = answer
            const known = now.drives.find(one => one.id === chosen.id)
            // The app was closed while the code was on the screen, so nobody may have it.
            if (answer.known && !answer.changed && known && known.code_shown) newCode(chosen.id)
            else if (answer.known && !answer.changed) start_()
            else if (answer.has) open("new")
            else if (far && typeof answer.free === "number" && total > answer.free)
                mayNotFit(qsTr("What you chose is larger than what is free there. You can turn something off, choose another place, or try it."), () => setUp(false))
            else setUp(!coded && !far)
        })
    }

    function pickDrive(place) {
        chosen = place
        if (aim === "use") { picked_ = true; trail = ["start"]; turn("setup"); return }
        if (isFar(place.id) && place.id.indexOf("/") < 0 && !place.device) {
            ask(["devices", place.id], "", answer => {
                devices = answer.devices.map(one => Object.assign({ device: true }, one))
                if (devices.length) open("whose")
                if (answer.closed) trouble = qsTr("Some folders there could not be looked at, as this account may not open them or they are damaged.")
                else if (!devices.length) trouble = none
            })
            return
        }
        ask(["peek", place.id], "", answer => {
            found = answer
            if (!answer.has) trouble = none
            else if (answer.known) showBackups()
            else if (answer.open) ask(["unlock", place.id, "--to-read"], "", showBackups)
            else open("type")
        })
    }
    readonly property string none: isFar(chosen.id) ? qsTr("There are no backups there.") : qsTr("There are no backups on this drive.")
    property var devices: []        // whose backups are on a place on the network

    // ---- connecting a place on the network -------------------------------------------------------

    property var login: ({})        // what was typed or answered so far; gone when it is connected or left
    property var shares: []
    readonly property var toRead: aim === "back" ? ["--to-read"] : []
    property var typed_: ({})       // the last answers but the password, so that a typo is not everything again
    function type(what) { keyboard.from = lines; keyboard.ask(what); if (what.text) { keyboard.text = what.text; keyboard.upper = false } }
    function connected(place) {
        login = {}
        backup.look()
        // The list of places does not have it yet.
        const one = { id: place.id, name: place.name, size: 0, kind: "far" }
        trail = aim === "use" ? ["start", "setup"] : ["start"]
        page = "drives"
        fresh = one
    }
    property var fresh: null        // connected just now; it goes on when the list of places has it
    onFreshChanged: goOnWithFresh()
    function goOnWithFresh() {
        const one = fresh && backup.places.find(place => place.id === fresh.id)
        if (one) { fresh = null; Qt.callLater(pickDrive, one) }
    }
    Connections { target: backup; function onPlacesChanged() { window.goOnWithFresh() } }
    function connectNextcloud() {
        type({ title: qsTr("The address of your Nextcloud, as in a browser"), finish: qsTr("Next"), least: 3, address: true, text: typed_.cloud || "", done: typed => {
            typed_ = Object.assign({}, typed_, { cloud: typed })
            ask(["nextcloud"], typed, answer => { login = Object.assign({ since: Date.now() }, answer); open("allow") }) } })
    }
    Timer {
        running: window.page === "allow" && !window.waiting && !!window.login.ticket
        interval: 2000
        repeat: true
        property bool asking: false
        onTriggered: {
            if (asking) return
            const ticket = window.login.ticket
            asking = true
            backup.ask(["nextcloud-wait", ...window.toRead], ticket, answer => {
                asking = false
                if (window.login.ticket !== ticket) return  // It was left meanwhile.
                if (answer.error) { window.login = {}; window.trouble = window.explain(answer) }
                else if (answer.id) window.connected(answer)
                // A Nextcloud forgets the question after twenty minutes, without saying so.
                else if (Date.now() - window.login.since > 19 * 60000) { window.login = {}; window.trouble = qsTr("Nobody allowed it in time. Go back and start again.") }
            })
        }
    }
    function forgetPlace(place) {
        sheet.from = lines
        sheet.ask({
            title: qsTr("Forget “%1”?").arg(place.name),
            text: qsTr("The backups there stay. This device can open them afterwards only when you connect the place again and type their code of 20 digits."),
            choices: [{ sign: "close", label: qsTr("Cancel") }, { sign: "delete", danger: true, label: qsTr("Forget it"), run: () => ask(["forget", place.id], "", () => {
                if (picked_ && chosen.id === place.id) picked_ = false
                if (suggested && suggested.id === place.id) suggested = null
                backup.look()
            }) }]
        })
    }
    /// Asks for one thing after the other. QUESTIONS: { name, title: function, least, secret, digits, address }
    function askFor(questions, done) {
        const next = (at, said) => {
            if (at === questions.length) { done(said); return }
            const one = questions[at]
            type({ title: one.title(said), finish: qsTr("Next"), least: one.least || 1, secret: !!one.secret, digits: !!one.digits, address: !!one.address, text: one.secret ? "" : typed_[one.name] || "", done: typed => {
                if (!one.secret) typed_ = Object.assign({}, typed_, { [one.name]: typed })
                Qt.callLater(next, at + 1, Object.assign({}, said, { [one.name]: typed }))
            } })
        }
        next(0, {})
    }
    function connectComputer() {
        askFor([{ name: "computer", title: () => qsTr("The computer's name or address. A folder can follow, as in “nas/backups”."), digits: true, address: true }, { name: "account", title: said => qsTr("Your name on “%1”").arg(said.computer) }],
            said => ask(["computer"], JSON.stringify({ address: said.computer, user: said.account }), answer => {
                login = { address: said.computer, user: said.account, key: answer.key, print: answer.print }
                open("key")
            }))
    }
    function trustComputer() {
        type({ title: qsTr("Password of %1").arg(login.user), finish: qsTr("Next"), least: 1, secret: true, done: password =>
            ask(["computer", ...toRead], JSON.stringify({ address: login.address, user: login.user, key: login.key, password: password }), connected) })
    }
    function connectStorage(service) {
        askFor([...(service === "b2" ? [] : [{ name: "endpoint", title: () => qsTr("The address of the storage, called “endpoint” there"), least: 3, address: true }]),
            { name: "bucket", title: () => qsTr("The name of the bucket"), least: 3 },
            { name: "keyId", title: () => service === "b2" ? qsTr("The keyID") : qsTr("The access key") },
            { name: "secret", title: () => service === "b2" ? qsTr("The application key") : qsTr("The secret key"), secret: true }],
            said => ask(["storage", ...toRead], JSON.stringify({ service: service, address: said.endpoint || "", bucket: said.bucket, user: said.keyId, password: said.secret }), connected))
    }
    function connectNas() {
        type({ title: qsTr("The name or address of the network drive"), finish: qsTr("Next"), least: 1, digits: true, address: true, text: typed_.nas || "", done: address =>
            Qt.callLater(type, { title: qsTr("Your name on “%1”").arg(address), finish: qsTr("Next"), least: 1, text: typed_.user || "", done: user =>
                Qt.callLater(type, { title: qsTr("Password of %1").arg(user), finish: qsTr("Next"), secret: true, done: password => {
                    typed_ = Object.assign({}, typed_, { nas: address, user: user })
                    login = { address: address, user: user, password: password }
                    askNas()
                } }) }) })
    }
    function askNas(share) {
        ask(["nas", ...toRead], JSON.stringify(Object.assign({}, login, share ? { share: share } : {})), answer => {
            if (answer.id) connected(answer)
            else if (!answer.shares.length) { login = {}; trouble = qsTr("This account sees no folder there.") }
            else { shares = answer.shares; open("shares") }
        })
    }
    function showBackups() {
        ask(["list", chosen.id], "", answer => {
            backups = answer.backups
            if (page === "type") turn("backups"); else open("backups")
            if (!backups.length) trouble = none
        })
    }
    function entered(typed) {
        ask(["unlock", chosen.id, ...toRead], typed, () => { if (aim === "back") showBackups(); else start_() })
    }
    function setUp(open_) {
        ask(["set-up", chosen.id, ...(open_ ? ["--open"] : [])], "", answer => {
            code = answer.code || ""
            codeOf = chosen.id
            instead = false
            if (code) { trail = []; turn("code") } else start_()
        })
    }
    function putBack(only) {
        sheet.from = lines
        sheet.ask({
            title: only.length ? qsTr("Put these back?") : qsTr("Put everything back?"),
            text: qsTr("Everything comes into a new folder. Nothing that is on this device is changed.") + "\n\n" + notYet,
            choices: [{ sign: "check", label: qsTr("Put back"), run: () => begin(["fetch", chosen.id, one.id, ...[].concat(...only.map(name => ["--only", name]))]) },
                { sign: "close", label: qsTr("Cancel") }]
        })
    }

    // ---- the pages -----------------------------------------------------------------------------

    readonly property var words_: ({
        start: () => !drive ? { heading: qsTr("Keep your things safe"), about: qsTr("Backup keeps a copy of your photos, files and contacts on a USB drive, in your Nextcloud or on a network drive at home. If this device breaks, is erased or gets replaced, you put them back from there. Nothing is saved before you have chosen where.") + "\n\n" + notYet }
            : { heading: drive.trouble ? qsTr("The last backup did not work") : drive.last ? qsTr("Your things are backed up") : qsTr("Nothing is backed up yet"),
                about: (drive.trouble ? explain(drive.trouble, drive.id) + "\n" : "") + (drive.last ? qsTr("Last time: %1, on “%2”.").arg(day(drive.last)).arg(drive.name) : drive.trouble ? "" : qsTr("“%1” is ready.").arg(drive.name))
                    + (drive.unread && drive.unread.length ? "\n" + qsTr("Not in the backup: %1").arg(drive.unread.join(", ")) : "") },
        drives: () => ({ heading: aim === "back" ? qsTr("Where is your backup?") : qsTr("Choose where"),
            about: aim === "back" ? qsTr("Plug in the drive with your backup, or connect the place where it is.") : qsTr("Plug in a USB stick or disk, or connect a place. What is there stays, and the backup gets a folder of its own. Twice as much room as what you keep on this device lasts for years.") }),
        allow: () => ({ heading: qsTr("Allow it in your Nextcloud"), about: login.ticket ? qsTr("Scan this with your phone, sign in to your Nextcloud there and press “Grant access”. This page goes on by itself.") + "\n\n" + qsTr("Backup never sees your password. You can take its access away in your Nextcloud's settings at any time.") : "" }),
        shares: () => ({ heading: qsTr("Which folder?"), about: qsTr("These are the shared folders on “%1”. The backup gets a folder of its own in the one you choose.").arg(login.address || "") }),
        more: () => ({ heading: qsTr("More places"), about: qsTr("For people who know their way around. The simplest are a USB drive, a Nextcloud or a network drive.") }),
        key: () => ({ heading: qsTr("Is this the right computer?"), about: qsTr("“%1” shows this key. If you can, compare it with the one on the computer itself. From now on, nothing is sent there if the key is another one.").arg(login.address || "") }),
        storage: () => ({ heading: qsTr("Storage with keys"), about: qsTr("You pay the provider for each gigabyte. Create a bucket there that is not public, and a pair of keys that may read, write and delete in it.") }),
        whose: () => ({ heading: qsTr("Whose backup?"), about: qsTr("Each device has its own there, with its own code.") }),
        "new": () => ({ heading: qsTr("There are backups on it already"), about: (found.devices || []).map(one => qsTr("%1: %2").arg(one.name).arg(day(one.last))).join("\n") }),
        setup: () => ({ heading: qsTr("Back up this device"), about: (sameDrive && now.choice ? qsTr("Changes count once you press one of the first two buttons.") : qsTr("Everything is filled in already. Change what you like, then press “Back up”. Nothing is saved before that.")) + "\n\n" + qsTr("New folders are saved too. What you turn off stays in older backups.") + "\n\n" + notYet }),
        often: () => ({ heading: qsTr("How often?"), about: far ? qsTr("By itself, while the place can be reached. Not over a connection where data is limited.") : qsTr("By itself, while the drive is plugged in.") }),
        code: () => ({ heading: qsTr("Keep this code"), about: qsTr("Write it down or take a photo of it, and don't keep it only on this device. Without it nobody can open the backup on a new device, not even us.") }),
        type: () => ({ heading: qsTr("Type the code"), about: qsTr("The 20 digits that were shown when “%1” was set up.").arg(chosen.name || "") }),
        backups: () => ({ heading: qsTr("Which backup?"), about: qsTr("The newest is first.") }),
        what: () => ({ heading: qsTr("What do you want back?"), about: one.name ? qsTr("%1: %2").arg(one.name).arg(day(one.time)) : "" }),
        busy: () => ({ heading: ({ backup: qsTr("Backing up"), check: qsTr("Checking the backup"), room: qsTr("Making room"), fetch: qsTr("Getting your things") })[now.now ? now.now.doing : ""] || qsTr("One moment"),
            about: isFar(now.now && now.now.doing === "fetch" && chosen.id || now.drive) ? qsTr("Leave the device on and connected. The first backup can take many hours, and you can use the device meanwhile.") : qsTr("Leave the drive plugged in. You can use the device meanwhile, it goes on by itself.") }),
        drive: () => ({ heading: drive ? drive.name : "", about: drive && drive.open ? qsTr("Whoever has this drive can open the backup.") : qsTr("The backup opens only with its code.") })
    })
    readonly property var says: words_[page] ? words_[page]() : { heading: "", about: "" }

    readonly property var lines_: ({
        start: () => {
            const list = []
            if (now.failed && now.failed.command !== "now") list.push({ kind: "says", sign: "warning", label: qsTr("Putting back did not work"), about: explain(now.failed, chosen.id) })
            if (drive) {
                list.push({ sign: "update", label: qsTr("Back up now"), about: drive.there ? "" : qsTr("Plug in “%1” first.").arg(drive.name), run: () => { if (!now.choice) prepare(); else if (drive.there) begin(["now"]); else trouble = errors.not_there } })
                list.push({ kind: "go", sign: "settings", label: qsTr("What is saved, where and how often"), about: now.choice ? everies[now.choice.every] : "", run: prepare })
            } else list.push({ kind: "go", sign: "plus", label: qsTr("Set up a backup"), run: prepare })
            list.push({ kind: "go", sign: "turn", label: qsTr("Put something back"), run: () => { aim = "back"; open("drives") } })
            if (drive) list.push({ kind: "go", sign: "settings", label: drive.far ? qsTr("The place and its code") : qsTr("The drive and its code"), says: drive.name, run: () => open("drive") })
            const last = now.result
            if (last) list.push({ kind: "says", sign: "info", label: qsTr("Your things are in the folder “%1”").arg(last.folder), about: [qsTr("Move them from there to where you want them."),
                last.failed ? qsTr("Not whole: %1").arg(last.failed) + " (" + last.lost.join(", ") + (last.failed > last.lost.length ? ", …" : "") + ")" : ""].filter(text => text).join("\n") })
            return list
        },
        drives: () => [
            ...backup.places.map(place => ({ kind: "go", sign: place.kind === "usb" ? "cable" : "globe", label: place.name, about: place.known ? qsTr("In use for backups") : "", says: place.size ? size(place.size) : "", run: () => pickDrive(place) })),
            ...(backup.places.some(place => place.kind === "usb") ? [] : [{ kind: "says", sign: "cable", label: qsTr("No drive is plugged in") }]),
            { kind: "head", label: qsTr("Connect a place") },
            { kind: "go", sign: "globe", label: qsTr("Nextcloud"), about: qsTr("Your own, or one that somebody runs for you."), run: () => connectNextcloud() },
            { kind: "go", sign: "nearby", label: qsTr("Network drive (NAS)"), about: qsTr("Or a shared folder of another computer."), run: connectNas },
            { kind: "go", sign: "plus", label: qsTr("More places"), about: qsTr("Another computer, or storage such as Backblaze B2 and Amazon S3."), run: () => open("more") },
            // One that is in use is left on its own page.
            ...(backup.places.some(place => place.kind !== "usb" && !place.known) ? [{ kind: "head", label: qsTr("Forget a place") }] : []),
            ...backup.places.filter(place => place.kind !== "usb" && !place.known).map(place => ({ sign: "delete", danger: true, label: place.name, about: qsTr("What is there stays. This device forgets how to sign in."),
                run: () => forgetPlace(place) }))],
        allow: () => login.login ? [{ kind: "go", sign: "globe", label: qsTr("Open the page on this device"), run: () => Qt.openUrlExternally(login.login) }] : [],
        shares: () => shares.map(name => ({ kind: "go", sign: "open", label: name, run: () => askNas(name) })),
        more: () => [
            { kind: "go", sign: "nearby", label: qsTr("Another computer (SFTP)"), about: qsTr("A Linux computer, a Mac, a NAS or a rented server that lets you in with SSH and a password."), run: connectComputer },
            { kind: "go", sign: "globe", label: qsTr("Storage with keys"), about: qsTr("Backblaze B2, Amazon S3, Wasabi, Cloudflare R2 and others."), run: () => open("storage") }],
        key: () => [{ kind: "says", sign: "lock", label: login.print || "" }, { sign: "check", label: qsTr("Yes, go on"), run: trustComputer }, { sign: "close", label: qsTr("Cancel"), run: back }],
        storage: () => [
            { kind: "go", sign: "globe", label: "Backblaze B2", run: () => connectStorage("b2") },
            { kind: "go", sign: "globe", label: qsTr("Any other with S3"), about: qsTr("Amazon S3, Wasabi, Cloudflare R2, Hetzner and others."), run: () => connectStorage("s3") }],
        whose: () => devices.map(one_ => ({ kind: "go", sign: "backup", label: one_.name || qsTr("A device"), about: one_.last ? day(one_.last) : "", says: one_.mine ? qsTr("This device") : "", run: () => pickDrive(one_) })),
        "new": () => [
                { kind: "go", sign: "plus", label: far ? qsTr("Go on with them") : qsTr("Add this device to them"), about: found.open ? "" : far ? qsTr("With their code.") : qsTr("With the code of the drive."), run: () => { if (found.open) entered(""); else open("type") } },
                { sign: "begin", label: qsTr("Start a new backup"), about: qsTr("For when the code is lost. The old backups are put aside, not deleted."), run: () => setUp(!coded && !far) }],
        setup: () => [
            { sign: "check", label: qsTr("Back up"), says: total ? size(total) : "", run: pressed },
            ...(sameDrive && now.choice ? [{ sign: "check", label: qsTr("Only keep these settings"), about: qsTr("Without a backup right now."), run: () => { if (kept.length) choose(home); else trouble = errors.nothing_chosen } }] : []),
            { kind: "go", sign: far ? "globe" : "cable", label: qsTr("Where"), about: target ? target.name : qsTr("A USB drive, a Nextcloud or a network drive."), run: () => open("drives") },
            { kind: "go", sign: "clock", label: qsTr("How often"), about: everies[every], run: () => open("often") },
            ...(sameDrive ? [] : far ? [{ kind: "says", sign: "lock", label: qsTr("Always locked with a code"), about: qsTr("You get 20 digits to write down. Whoever runs the place cannot open it without them.") }] : [{ kind: "switch", sign: "lock", label: qsTr("Lock it with a code"), about: coded ? qsTr("You get 20 digits to write down. Without them nobody can open it.") : qsTr("Whoever has the drive can open it."), value: coded, run: () => coded = !coded }]),
            { kind: "head", label: qsTr("What is saved") },
            ...items.map(item => ({ kind: "switch", sign: "open", label: called(item), about: counted(item.id) ? size(sizes[item.id]) : "", value: off.indexOf(item.id) < 0, run: () => { off = off.indexOf(item.id) < 0 ? [...off, item.id] : off.filter(id => id !== item.id) } }))],
        often: () => [["day", qsTr("You lose a day's work at most.")], ["week", far ? qsTr("For a slow connection.") : qsTr("For a drive that you plug in now and then.")], ["never", qsTr("Nothing happens by itself.")]]
            .map(one => ({ sign: every === one[0] ? "check" : "clock", label: everies[one[0]], about: one[1], run: () => { every = one[0]; back() } })),
        code: () => [{ sign: "check", label: qsTr("I have kept it"), run: () => {
            const kept = () => { if (instead && drive && drive.id === codeOf) home(); else start_() }
            if (instead) ask(["only-code", codeOf], code, kept); else kept()
        } }],
        backups: () => backups.map(one_ => ({ kind: "go", sign: "clock", label: day(one_.time), about: one_.mine ? qsTr("This device") : one_.name, says: one_.bytes ? size(one_.bytes) : "",
            run: () => { one = one_; picked = {}; ask(["look", chosen.id, one_.id], "", answer => { folders = answer.folders; open("what") }) } })),
        what: () => {
            const names = folders.filter(name => picked[name])
            const toggle = name => { picked = Object.assign({}, picked, { [name]: !picked[name] }) }
            return [{ sign: "check", label: names.length ? qsTr("Put back what is chosen") : qsTr("Everything"), about: names.length ? "" : qsTr("For a new device, or one that was erased."), run: () => putBack(names) },
                { kind: "head", label: qsTr("Or only some of it") },
                ...folders.map(name => ({ kind: "switch", sign: "open", label: name, value: !!picked[name], run: () => toggle(name) }))]
        },
        busy: () => [{ sign: "close", label: qsTr("Stop"), run: () => backup.ask(["stop"], "", () => {}) }],
        drive: () => [
            ...(drive && !drive.open ? [{ sign: "lock", label: qsTr("Get a new code"), about: qsTr("If the old one is lost. It stops working when you have kept the new one."), run: () => newCode(drive.id) }] : []),
            { sign: "delete", danger: true, label: drive && drive.far ? qsTr("Stop backing up there") : qsTr("Stop backing up to this drive"), about: drive && drive.far ? qsTr("What is there stays, and still opens with its code. This device forgets how to sign in.") : qsTr("What is on it stays, and still opens with its code."), run: () => ask(["forget", drive.id], "", home) }]
    })
    function newCode(id) { ask(["new-code", id], "", answer => { codeOf = id; code = answer.code; instead = true; trail = []; turn("code") }) }

    Component.onCompleted: { if (toPutBack) { aim = "back"; page = "drives"; trail = ["start"] } lines.forceActiveFocus(); lines.toFirst() }

    Item {
        id: everything
        anchors.fill: parent
        LayoutMirroring.enabled: device.rightToLeft
        LayoutMirroring.childrenInherit: true
        readonly property real edge: window.upright ? 48 * Look.u : Look.side / device.size
        // The list takes no keys while something is waited for, but a remote's Back has to work.
        Item { id: patience; Keys.onPressed: event => { if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) { event.accepted = true; window.back() } } }
        Image { anchors.fill: parent; visible: !Look.contrast; source: "image://glow/7a56a8"; sourceSize.width: 640 }

        Column {
            id: words
            spacing: 20 * Look.u
            anchors { left: parent.left; top: parent.top; leftMargin: everything.edge }
            anchors.topMargin: window.upright ? 72 * Look.u : Math.min(230 * Look.u, parent.height * 0.21)
            width: window.upright ? parent.width - 2 * everything.edge : Math.min(700 * Look.u, parent.width * 0.38)
            Sign { anchors.left: parent.left; name: "backup"; size: 76 * Look.u; colour: Look.accent }
            Words { width: parent.width; text: window.says.heading; wrapMode: Text.Wrap; font { pixelSize: 54 * Look.u; weight: Font.Bold } Accessible.role: Accessible.Heading; Accessible.name: text }
            Words { width: parent.width; visible: text !== ""; text: window.says.about; color: Look.dim; wrapMode: Text.Wrap; maximumLineCount: 12; font.pixelSize: 28 * Look.u }
            Rectangle {
                id: bar
                readonly property var part: window.now.now ? window.now.now.part : null
                visible: window.page === "busy"
                width: parent.width; height: 14 * Look.u; radius: height / 2
                color: "#454c5c"
                Accessible.role: Accessible.ProgressBar
                Accessible.name: percent.text
                Rectangle {
                    visible: typeof bar.part === "number"
                    width: Math.max(parent.height, parent.width * (bar.part || 0)); height: parent.height; radius: height / 2; color: Look.deepAccent
                    Behavior on width { NumberAnimation { duration: Look.slow } }
                }
            }
            Words {
                id: percent
                visible: bar.visible && text !== ""
                text: typeof bar.part === "number" ? Math.floor(bar.part * 100) + "%" : ""
                font { pixelSize: 30 * Look.u; features: { "tnum": 1 } }
            }
            Words { visible: window.waiting && !digits.checking; text: qsTr("One moment"); color: Look.dim; font.pixelSize: 28 * Look.u }
            Words { width: parent.width; visible: text !== ""; text: window.trouble; color: Look.bad; wrapMode: Text.Wrap; maximumLineCount: 6; font.pixelSize: 28 * Look.u; Accessible.role: Accessible.AlertMessage; Accessible.name: text }
        }
        Item {
            id: rest
            anchors { right: parent.right; rightMargin: everything.edge }
            y: window.upright ? words.y + words.height + 40 * Look.u : everything.edge
            width: window.upright ? parent.width - 2 * everything.edge : parent.width - words.width - 3 * everything.edge
            height: parent.height - y - everything.edge
            Rectangle {
                id: card
                visible: window.page === "code"
                width: parent.width; height: 200 * Look.u; radius: 28 * Look.u
                y: window.upright ? 0 : words.y - rest.y
                color: Look.surface
                border { width: 2 * Look.u; color: Look.accent }
                Code { anchors.centerIn: parent; digits: window.code; size: Math.min(58 * Look.u, card.width / 19.5) }
            }
            Rectangle {
                id: scan
                visible: window.page === "allow" && picture.status === Image.Ready
                width: Math.min(440 * Look.u, parent.width); height: width; radius: 28 * Look.u
                y: card.y
                color: "white"
                Image { id: picture; anchors { fill: parent; margins: 24 * Look.u } source: window.login.picture || ""; smooth: false; fillMode: Image.PreserveAspectFit; Accessible.role: Accessible.Graphic; Accessible.name: qsTr("A picture to scan with your phone") }
            }
            Lines {
                id: lines
                visible: window.page !== "type"
                enabled: visible && !window.waiting && !keyboard.visible
                // A short list begins beside the words, a long one has the whole height.
                readonly property real beside: window.upright ? 0 : words.y - rest.y
                anchors { fill: parent; topMargin: card.visible ? card.y + card.height + 32 * Look.u : scan.visible ? scan.y + scan.height + 32 * Look.u : contentHeight < rest.height - beside ? beside : 0 }
                list: (window.lines_[window.page] || (() => []))()
                opacity: window.waiting ? 0.4 : 1
                onBack: window.back()
                focus: true
                onEnabledChanged: if (enabled && window.page !== "type" && !sheet.visible) forceActiveFocus()
            }
            Digits { id: digits; anchors.fill: parent; visible: window.page === "type"; enabled: visible; onEntered: code => window.entered(code); onBack: window.back() }
        }
        // Only for touch and a mouse: a remote and a keyboard have a key for it.
        Rectangle {
            visible: backup.edition !== "tv" && (window.trail.length > 0 || window.page === "busy")
            anchors { left: parent.left; bottom: parent.bottom; margins: everything.edge }
            width: backWords.width + 100 * Look.u; height: 76 * Look.u; radius: height / 2
            color: "#262d3b"
            Accessible.role: Accessible.Button
            Accessible.name: backWords.text
            TapHandler { onTapped: window.back() }
            Row {
                anchors.centerIn: parent
                spacing: 12 * Look.u
                Sign { name: device.rightToLeft ? "right" : "left"; size: 28 * Look.u; anchors.verticalCenter: parent.verticalCenter }
                Words { id: backWords; text: qsTr("Back") }
            }
        }
    }
    Keyboard { id: keyboard; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }
    Sheet { id: sheet; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }
}
