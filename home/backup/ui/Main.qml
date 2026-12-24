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
    property var backups: []
    property var one: ({})              // the backup that is being looked at
    property var folders: []
    property var picked: ({})
    property bool started: false        // from here, so the result is shown when it ends

    // ---- words ---------------------------------------------------------------------------------

    /// What goes wrong, by what engine calls it.
    readonly property var errors: ({
        busy: qsTr("Something else is still going on. Try again when it is done."),
        not_there: qsTr("The drive is not plugged in."),
        read_only: qsTr("Nothing can be written to this drive. Some have a small switch for that, and some are at the end of their life."),
        in_use: qsTr("Another app is using this drive. Close it and try again."),
        cannot_open: qsTr("This drive cannot be opened. It may be empty, broken or made for another kind of device."),
        cannot: qsTr("That did not work. Try again, and restart the device if it goes on."),
        failed: qsTr("That did not work. Try again, and restart the device if it goes on."),
        gone: qsTr("The backup cannot be found on this drive."),
        full: qsTr("The drive is full, although older backups were already removed. Use a larger one."),
        damaged: qsTr("Some of what is on this drive cannot be read any more. The drive may be failing: use another one."),
        wrong_code: qsTr("This code does not open the backups on this drive."),
        mistyped: qsTr("There is a wrong digit somewhere. Compare the code with your note."),
        needs_code: qsTr("This device does not know the code of this drive yet."),
        no_code: qsTr("This drive is used without a code."),
        no_drive: qsTr("Choose a drive first."),
        no_room: qsTr("There is not enough room on this device. Delete something, or put back only some folders."),
        unfinished: qsTr("The last putting back was cut off. Finish that first."),
        restart_first: qsTr("Restart the device first, to finish what was put back."),
        nothing: qsTr("There is nothing to undo any more."),
        apps: qsTr("Some apps could not be added. Is the device connected to the internet?"),
        stopped: qsTr("Stopped.")
    })
    function explain(answer) { return errors[answer.error] || errors.failed }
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
    function home() { trail = []; turn("start") }
    function back() {
        if (waiting) return
        if (page === "busy") { if (toPutBack || !started) Qt.quit(); else home(); return }
        if (!trail.length) { Qt.quit(); return }
        const last = trail[trail.length - 1]
        trail = trail.slice(0, -1)
        turn(last)
    }
    function ask(command, input, done) {
        waiting = true
        trouble = ""
        backup.ask(command, input, answer => {
            waiting = digits.checking = false
            if (answer.error) { trouble = explain(answer); if (answer.error === "mistyped" || answer.error === "wrong_code") return; digits.typed = "" }
            else done(answer)
        })
    }
    /// In the background: the page "busy" shows how far it is.
    function begin(command) { ask(["begin", ...command], "", () => { started = true; trail = []; turn("busy") }) }
    onNowChanged: {
        if (now.now && now.now.doing !== "short" && page === "start") { started = true; turn("busy") }
        else if (page === "busy" && !now.now && !waiting) ended.start()
        else ended.stop()
    }
    // Between being asked for and starting there is a moment in which nothing is going on.
    Timer { id: ended; interval: 2500; onTriggered: { if (window.now.now) return; window.home(); if (window.now.failed) window.trouble = window.explain(window.now.failed) } }
    Binding { target: backup; property: "looking"; value: window.page === "drives" }

    function pickDrive(place) {
        chosen = place
        ask(["peek", place.id], "", answer => {
            found = answer
            if (aim === "back") {
                if (!answer.has) trouble = qsTr("There are no backups on this drive.")
                else if (answer.known) showBackups()
                else if (answer.open) ask(["unlock", place.id], "", showBackups)
                else open("type")
            } else if (answer.known) ask(["use", place.id], "", home)
            else open("new")
        })
    }
    function showBackups() {
        ask(["list", chosen.id], "", answer => {
            backups = answer.backups
            if (page === "type") turn("backups"); else open("backups")
            if (!backups.length) trouble = qsTr("There are no backups on this drive.")
        })
    }
    function entered(typed) {
        ask(["unlock", chosen.id], typed, () => { if (aim === "back") showBackups(); else ask(["use", chosen.id], "", home) })
    }
    function setUp(open_) {
        ask(["set-up", chosen.id, ...(open_ ? ["--open"] : [])], "", answer => {
            code = answer.code || ""
            if (code) { trail = []; turn("code") } else begin(["now"])
        })
    }
    function putBack(only) {
        sheet.from = lines
        sheet.ask({
            title: only.length ? qsTr("Put these back?") : qsTr("Put everything back?"),
            text: qsTr("Your own files are never replaced: where another one has the same name, you get both. Apps' settings become as they were in the backup, after a restart, and that can be undone for 30 days."),
            choices: [{ sign: "check", label: qsTr("Put back"), run: () => begin(["fetch", chosen.id, one.id, ...[].concat(...only.map(name => ["--only", name]))]) },
                { sign: "close", label: qsTr("Cancel") }]
        })
    }

    // ---- the pages -----------------------------------------------------------------------------

    readonly property var words_: ({
        start: () => !drive ? { heading: qsTr("Keep your things safe"), about: qsTr("Backup keeps a copy of your photos, files, apps' settings and Wi-Fi networks on a USB drive. If this device breaks, is erased or gets replaced, you put them back from there. Nothing goes over the internet.") }
            : { heading: drive.trouble ? qsTr("The last backup did not work") : drive.last ? qsTr("Your things are backed up") : qsTr("Nothing is backed up yet"),
                about: (drive.trouble ? explain(drive.trouble) + "\n" : "") + (drive.last ? qsTr("Last time: %1, on “%2”.").arg(day(drive.last)).arg(drive.name) : drive.trouble ? "" : qsTr("The drive “%1” is ready.").arg(drive.name))
                    + (drive.unread && drive.unread.length ? "\n" + qsTr("Could not be read, so it is not in the backup: %1").arg(drive.unread.join(", ")) : "") },
        drives: () => ({ heading: aim === "back" ? qsTr("Where is your backup?") : qsTr("Choose a drive"),
            about: aim === "back" ? qsTr("Plug in the drive with your backup.") : qsTr("Plug in a USB stick or disk. What is on it stays, and the backup gets a folder of its own. One that is twice as large as what you keep on this device lasts for years.") }),
        "new": () => found.has ? { heading: qsTr("There are backups on it already"), about: (found.devices || []).map(one => qsTr("%1: %2").arg(one.name).arg(day(one.last))).join("\n") }
            : { heading: qsTr("Who may open your backup?"), about: qsTr("It holds your files, and what apps know about you.") },
        code: () => ({ heading: qsTr("Keep this code"), about: qsTr("Write it down or take a photo of it, and don't keep it only on this device. Without it nobody can open the backup on a new device, not even us.") }),
        type: () => ({ heading: qsTr("Type the code"), about: qsTr("The 20 digits that were shown when “%1” was set up.").arg(chosen.name || "") }),
        backups: () => ({ heading: qsTr("Which backup?"), about: qsTr("The newest is first.") }),
        what: () => ({ heading: qsTr("What do you want back?"), about: one.name ? qsTr("%1: %2").arg(one.name).arg(day(one.time)) : "" }),
        busy: () => ({ heading: ({ backup: qsTr("Backing up"), check: qsTr("Checking the backup"), room: qsTr("Making room on the drive"), fetch: qsTr("Getting your things"), put: qsTr("Putting your things in their place"), apps: qsTr("Adding your apps") })[now.now ? now.now.doing : ""] || qsTr("One moment"),
            about: qsTr("Leave the drive plugged in. You can use the device meanwhile, it goes on by itself.") }),
        drive: () => ({ heading: drive ? drive.name : "", about: drive && drive.open ? qsTr("Whoever has this drive can open the backup.") : qsTr("The backup opens only with its code.") })
    })
    readonly property var says: words_[page] ? words_[page]() : { heading: "", about: "" }

    readonly property var lines_: ({
        start: () => {
            const list = []
            if (now.unfinished) list.push({ sign: "warning", label: qsTr("Finish putting your things back"), about: (now.failed ? explain(now.failed) + "\n" : "") + qsTr("It did not end yet. What is in its place stays there."), run: () => begin(["go-on"]) })
            if (now.restart) list.push({ sign: "restart", label: qsTr("Restart now"), about: qsTr("Apps' settings are put in their place while it starts."), run: () => backup.restartDevice() })
            if (now.apps && !now.restart) list.push({ sign: "market", label: qsTr("Add your apps again"), about: qsTr("Apps from the backup that are missing here: %1. They come from the internet.").arg(now.apps), run: () => begin(["apps"]) })
            if (drive) {
                list.push({ sign: "update", label: qsTr("Back up now"), about: drive.there ? "" : qsTr("Plug in “%1” first.").arg(drive.name), run: () => { if (drive.there) begin(["now"]); else trouble = errors.not_there } })
                list.push({ kind: "switch", sign: "clock", label: qsTr("Every day by itself"), about: qsTr("While the drive is plugged in."), value: now.automatic, run: () => ask(["automatic", now.automatic ? "off" : "on"], "", () => {}) })
            } else list.push({ kind: "go", sign: "plus", label: qsTr("Set up a backup"), run: () => { aim = "use"; open("drives") } })
            list.push({ kind: "go", sign: "turn", label: qsTr("Put something back"), run: () => { aim = "back"; open("drives") } })
            if (now.undo && !now.restart) list.push({ sign: "turn", label: qsTr("Undo the last putting back"), about: qsTr("Apps' settings become as they were before. Your own files stay."), run: undo })
            if (drive) list.push({ kind: "go", sign: "settings", label: qsTr("The drive and its code"), says: drive.name, run: () => open("drive") })
            const last = now.result
            if (last) list.push({ kind: "says", sign: "info", label: qsTr("Put back: %1").arg(day(last.at)), about: [
                qsTr("New files: %1").arg(last.put), qsTr("Already here: %1").arg(last.same), last.kept_both ? qsTr("Kept twice, as they differ: %1").arg(last.kept_both) : "",
                last.failed ? qsTr("Could not be put back: %1").arg(last.failed) + (last.lost && last.lost.length ? " (" + last.lost.join(", ") + (last.failed > last.lost.length ? ", …" : "") + ")" : "") : "",
                last.unknown ? qsTr("The Wi-Fi networks and the list of apps could not be read.") : "",
                last.not_joined && last.not_joined.length ? qsTr("Wi-Fi networks that could not be added: %1").arg(last.not_joined.join(", ")) : ""].filter(text => text).join("\n") })
            if (now.swapped && now.swapped.failed.length) list.push({ kind: "says", sign: "warning", label: qsTr("Some settings could not be put back"), about: now.swapped.failed.join(", ") })
            return list
        },
        drives: () => backup.places.length ? backup.places.map(place => ({ kind: "go", sign: "cable", label: place.name, about: place.known ? qsTr("In use for backups") : "", says: size(place.size), run: () => pickDrive(place) }))
            : [{ kind: "says", sign: "cable", label: qsTr("No drive is plugged in") }],
        "new": () => found.has ? [
                { kind: "go", sign: "plus", label: qsTr("Add this device to them"), about: found.open ? "" : qsTr("With the code of the drive."), run: () => { if (found.open) entered(""); else open("type") } },
                { sign: "begin", label: qsTr("Start a new backup"), about: qsTr("For when the code is lost. The old backups are put aside on the drive, not deleted."), run: () => { found = Object.assign({}, found, { has: false }); lines.toFirst() } }]
            : [{ sign: "lock", label: qsTr("Only who has the code"), about: qsTr("You get a code of 20 digits to write down. Best if the drive leaves the house or could be stolen."), run: () => setUp(false) },
                { sign: "open", label: qsTr("Whoever has the drive"), about: qsTr("No code to lose. Passwords of Wi-Fi networks are left out."), run: () => setUp(true) }],
        code: () => [{ sign: "check", label: qsTr("I have kept it"), run: () => { code = ""; if (drive && !drive.last) begin(["now"]); else home() } }],
        backups: () => backups.map(one_ => ({ kind: "go", sign: "clock", label: day(one_.time), about: one_.mine ? qsTr("This device") : one_.name, says: one_.bytes ? size(one_.bytes) : "",
            run: () => { one = one_; picked = {}; ask(["look", chosen.id, one_.id], "", answer => { folders = [...answer.folders, ...(answer.apps ? ["."] : [])]; open("what") }) } })),
        what: () => {
            const names = folders.filter(name => picked[name])
            const toggle = name => { picked = Object.assign({}, picked, { [name]: !picked[name] }) }
            return [{ sign: "check", label: names.length ? qsTr("Put back what is chosen") : qsTr("Everything"), about: names.length ? "" : qsTr("For a new device, or one that was erased."), run: () => putBack(names) },
                { kind: "head", label: qsTr("Or only some of it") },
                ...folders.map(name => ({ kind: "switch", sign: name === "." ? "settings" : "open", label: name === "." ? qsTr("Apps' settings, sign-ins and saved games") : name, value: !!picked[name], run: () => toggle(name) }))]
        },
        busy: () => [{ sign: "close", label: qsTr("Stop"), about: now.now && now.now.doing === "put" ? qsTr("You can finish it later.") : "", run: () => backup.ask(["stop"], "", () => {}) }],
        drive: () => [
            ...(drive && !drive.open ? [{ sign: "lock", label: qsTr("Get a new code"), about: qsTr("If the old one is lost. It stops working then."), run: newCode }] : []),
            { kind: "go", sign: "cable", label: qsTr("Use another drive"), run: () => { aim = "use"; open("drives") } },
            { sign: "delete", danger: true, label: qsTr("Stop backing up to this drive"), about: qsTr("What is on it stays, and still opens with its code."), run: () => ask(["forget", drive.id], "", home) }]
    })
    function newCode() { ask(["new-code", drive.id], "", answer => { code = answer.code; trail = []; turn("code") }) }
    function undo() {
        sheet.from = lines
        sheet.ask({ title: qsTr("Undo the last putting back?"), text: qsTr("Apps' settings become as they were before. Your own files stay."),
            choices: [{ sign: "check", label: qsTr("Undo"), run: () => ask(["undo"], "", home) }, { sign: "close", label: qsTr("Cancel") }] })
    }

    Component.onCompleted: { if (toPutBack) { aim = "back"; page = "drives"; trail = ["start"] } lines.forceActiveFocus(); lines.toFirst() }

    Item {
        id: everything
        anchors.fill: parent
        LayoutMirroring.enabled: device.rightToLeft
        LayoutMirroring.childrenInherit: true
        readonly property real edge: window.upright ? 48 * Look.u : Look.side / device.size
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
            Lines {
                id: lines
                visible: window.page !== "type"
                enabled: visible && !window.waiting
                // A short list begins beside the words, a long one has the whole height.
                readonly property real beside: window.upright ? 0 : words.y - rest.y
                anchors { fill: parent; topMargin: card.visible ? card.y + card.height + 32 * Look.u : contentHeight < rest.height - beside ? beside : 0 }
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
    Sheet { id: sheet; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }
}
