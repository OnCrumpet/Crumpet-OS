// The first setup. One page after the other, each a list to choose from, so arrows and OK are
// enough. Touch and a mouse press the lines themselves. Upright, as on a phone, the words are over
// the list and not beside it.
import QtQuick
import "../ui"

Window {
    id: window
    title: "Crumpet Setup"
    visible: true
    visibility: Window.FullScreen
    color: Look.ground
    width: 1920
    height: 1080
    readonly property bool upright: height > width
    /// Larger letters need the room more than the edge does.
    readonly property real edge: Look.side / device.size
    // Upright, letters are as large as a phone shows them. The keys of the keyboard are made for a
    // wide screen, and ten of them have to fit beside each other. With large letters it would reach
    // under the two buttons in the corner.
    Binding {
        target: Look
        property: "lines"
        // On the page before the one that asks for the size they are large for everybody.
        value: !window.upright ? Math.min(window.height, window.width * 9 / 16) * (window.page === "language" ? Math.max(1, 1.3 / device.size) : 1) / (keyboard.visible ? Math.max(1, device.size / 1.25) : 1) : keyboard.visible ? window.width / device.size : window.width * 1.5
    }

    // After these comes "leaving", which stays on the screen until the home screen is there. See keep.cpp.
    readonly property var pages: ["language", "looks", "country", "zone", "devices", "sound", "keyboard", "network", "phones", "watch", "lock", "files", "recovery", "protection", "ready"].filter(one => !(
        one === "lock" && setup.edition === "tv" || (one === "files" || one === "recovery") && setup.edition !== "phone" || one === "phones" && !(setup.edition === "tv" && casting.able) || one === "watch" && !(setup.edition === "tv" && device.ownHome) || one === "sound" && !hearing.sound || one === "looks" && setup.edition === "tv" && !device.ownHome && page !== "looks" || cannotAsk(one)))
    property string page: "language"
    property bool all: false            // of the countries, or of the keyboards
    property string typed: ""           // to try the keyboard with
    property string trouble: ""
    property var question: null         // from a Bluetooth device: { heading, about, lines, no }
    property bool locks: false         // the lock screen asks for a PIN now
    property string recovery: ""       // the key that opens the files if the start code is forgotten
    property string connection: network.kind + network.name

    function cannotAsk(name) { return (name === "lock" || name === "protection") && !setup.canProtect(name) }
    /// What was chosen on the pages before decides this, so it is asked each time.
    function skips(name) {
        if (name === "zone") return setup.zones().length < 2
        if (name === "devices") return !bluetooth.able
        if (name === "sound") return !hearing.needed
        // A cable needs no choice. The settings have the networks too.
        if (name === "network") return network.kind === "cable"
        // Without a network nobody finds it. The app for casting asks as well.
        if (name === "phones") return network.kind === "none"
        // A phone and a TV have one on the screen, so it matters only where another was found.
        if (name === "keyboard") return setup.edition !== "desk" && !things.keyboard
        // Whoever takes a phone that nobody locks needs no restart to read it.
        if (name === "files") return !locks || !setup.canProtect(name)
        if (name === "recovery") return !recovery
        return cannotAsk(name)
    }
    function go(by) {
        let at = pages.indexOf(page) + by
        while (at > 0 && skips(pages[at])) {
            // For the one that is plugged in some day.
            if (by > 0 && pages[at] === "keyboard") setup.setKeyboard(setup.keyboards(false)[0].id)
            at += by
        }
        if (at >= 0) open(pages[at])
    }
    function open(name) {
        trouble = typed = ""
        all = false
        question = null
        page = name
        if (name === "network") network.look()
        // What was chosen may be in the long list only.
        const chosen = name === "country" ? setup.country : name === "keyboard" ? setup.keyboard : ""
        if (chosen && !lines.list.some(line => line.id === chosen)) all = true
        turn()
    }
    /// The list has other lines now, which nobody has read yet.
    function turn() { start(); turned.restart() }
    property bool answering: false
    property int unread: 500
    readonly property bool deaf: turned.running || answering
    function protect(mode, pin) { answering = true; if (page === "lock") locks = mode === "ask"; setup.protect(page, mode, pin) }
    /// The remote starts on what was chosen before, or else on what most people will want.
    function start() {
        lines.toFirst()
        const chosen = ({ language: setup.language, country: setup.country, zone: setup.zone, keyboard: setup.keyboard })[page]
        let at = chosen ? lines.list.findIndex(line => line.id === chosen) : -1
        if (at < 0) at = lines.list.findIndex(line => line.likely)
        if (at > 0) lines.currentIndex = lines.stay = at
        laidOut.restart()
        lines.forceActiveFocus()
    }
    function back() {
        if (answering) return
        if (question) question.no()
        else if (all) { all = false; start() }
        else if (page !== "language") {
            // Someone who cannot see may have pressed something first.
            if (pages.indexOf(page) === 1 && !aloud.on) offer.back()
            go(-1)
        }
        else offer.back()
    }

    readonly property string heading: {
        if (question) return question.heading
        // In the language that the remote is on, for who cannot read the one it starts with.
        if (page === "language") return setup.languages[Math.max(0, lines.currentIndex)].title
        return ({
            looks: qsTr("Can you read this well?"),
            devices: qsTr("What will you use here?"), sound: hearing.heading, watch: qsTr("What do you like?"), phones: qsTr("Should phones and computers always find this TV?"),
            country: qsTr("Where do you live?"), zone: qsTr("What time is it where you are?"), keyboard: qsTr("Choose your keyboard"),
            network: qsTr("Connect to the internet"), ready: qsTr("All set"), leaving: qsTr("One moment"),
            lock: letters ? qsTr("Lock the screen with a password?") : qsTr("Lock the screen with a PIN?"),
            files: qsTr("Protect your files with a start code?"), recovery: qsTr("Write this down now"), protection: qsTr("Protect this device with a PIN?") })[page]
    }
    /// A finger goes through a long list fast enough.
    readonly property string leaps: all && setup.edition !== "phone" ? "\n\n" + qsTr("Left and right go to the next letter.") : ""
    readonly property string about: question ? question.about : ({
        looks: qsTr("Choose a larger size if not. This page changes at once."),
        devices: qsTr("Earbuds, a controller, a remote or a keyboard. You can also skip this."),
        sound: hearing.about, watch: qsTr("What you choose stands first on the home screen. You can skip this."),
        language: remote.helping ? setup.languages[remote.turn % setup.languages.length].help : "",
        leaving: qsTr("The first start takes a little longer.") + " " + qsTr("The screen may go dark for a moment."), country: qsTr("This decides how dates, times and prices look.") + leaps, zone: qsTr("Choose a city with the same time as yours."),
        keyboard: typed ? qsTr("Try it: %1").arg(typed) : qsTr("If you have none, take the first one.") + leaps,
        phones: qsTr("They can then cast photos, films and music to it, from an app that can. AirPlay from an iPhone does not work yet."),
        network: "", lock: "",
        files: answering ? qsTr("One moment. Your files are being locked, which can take a minute.") : qsTr("A thief with a computer could read the files on a stolen phone, whatever the PIN is. A start code of 10 digits or more keeps them out. You type it only after the phone was restarted."),
        recovery: qsTr("This recovery key opens your files if you forget the start code. It is shown only now. Keep it on paper, and not with the phone. Without the code and the key nobody can open the files again, and neither can we."), protection: qsTr("It is for changes to the system itself. You never need it to add or remove apps, or to update."),
        ready: (device.ownHome ? (pads.buttons.ok ? qsTr("Try these buttons now, or press %1 to start.").arg(pads.buttons.ok) : qsTr("Try these buttons now, or press OK to start.")) + "\n\n" : "") + qsTr("You can change all of this later in the settings.") })[page]

    function linesNow() {
        if (question) return question.lines
        if (page === "leaving") return []
        if (page === "looks") return lookLines()
        if (page === "devices") return deviceLines()
        if (page === "sound") return hearing.lines()
        if (page === "language") return setup.languages.map(one => ({ id: one.id, label: one.name, run: () => { setup.setLanguage(one.id); window.go(1) } }))
        if (page === "country") {
            const list = setup.countries(all).map(one => ({ id: one.id, letter: one.letter || "", label: one.name, run: () => { setup.setCountry(one.id); window.go(1) } }))
            // English and Spanish are chosen by people who live anywhere: after the largest countries, which come
            // first there, not after all twenty.
            const large = setup.countries(all).filter(one => one.large).length
            if (!all) list.splice(large || list.length, 0, { label: qsTr("Another country"), kind: "go", run: () => { all = true; window.turn() } })
            return all ? lines.lettered(list) : list
        }
        if (page === "zone") return setup.zones().map(one => ({ id: one.id, likely: one.likely === true, label: one.name, about: (one.others || []).join(", "), says: one.time, run: () => { setup.setZone(one.id); window.go(1) } }))
        if (page === "keyboard") {
            const list = setup.keyboards(all).map(one => ({ id: one.id, letter: one.letter || "", label: one.name, run: () => { setup.setKeyboard(one.id); window.go(1) } }))
            if (!all) list.push({ label: qsTr("Another keyboard"), kind: "go", run: () => { all = true; window.turn() } })
            return all ? lines.lettered(list) : list
        }
        if (page === "network") return networkLines()
        if (page === "watch") return watchLines()
        if (page === "phones") return [
            { label: qsTr("Yes, always"), sign: "phone", likely: casting.on, about: qsTr("Others on your network see its name too. You are asked here before a new one may show anything."), run: () => window.cast(true) },
            // Nobody becomes visible to others by pressing OK without reading.
            { label: qsTr("Only while “Cast to this TV” is open"), likely: !casting.on, about: qsTr("That is an app on the home screen."), run: () => window.cast(false) }]
        if (page === "lock" && letters) return [
            { label: qsTr("Ask for a password"), sign: "lock", about: qsTr("When the computer starts, wakes up, or was left alone for a while."), run: () => window.askPin("") },
            { label: qsTr("Don't ask"), about: qsTr("Whoever sits down at the computer can then use it."), run: () => window.protect("open", "") }]
        if (page === "lock") return [
            { label: qsTr("Ask for a PIN"), sign: "lock", about: qsTr("Each time the phone is woken up."), run: () => window.askPin("") },
            { label: qsTr("Don't ask"), about: qsTr("Whoever picks up the phone can then use it."), run: () => window.protect("open", "") }]
        if (page === "files") return [
            { label: qsTr("Choose a start code"), sign: "lock", about: qsTr("Until you have typed it after a restart, the phone cannot ring or sound an alarm."), run: () => window.askPin("") },
            { label: qsTr("Don't use one"), about: qsTr("Nothing more to remember. Whoever steals the phone can get at your files."), run: () => window.protect("open", "") }]
        if (page === "recovery") return [
            { kind: "says", sign: "lock", label: window.inGroups(recovery) },
            { label: qsTr("I have written it down"), sign: "check", run: () => window.go(1) }]
        if (page === "protection") return [
            { label: qsTr("Ask for a PIN"), sign: "lock", about: qsTr("Before a person or an app changes the system or erases everything."), run: () => window.askPin("") },
            // Highlighted on a TV, where nobody expects to be asked for a PIN.
            { label: qsTr("Don't ask"), likely: setup.edition === "tv", about: qsTr("Nothing to remember. Whoever uses this device can then change or erase the system, and so can an app, so add only apps you trust.") + (device.ownHome ? " " + qsTr("You can choose a PIN later in the settings.") : ""), run: () => window.protect("open", "") },
            ...(setup.edition === "tv" && device.ownHome ? [{ kind: "says", sign: "people", label: qsTr("Children on this TV?"), about: qsTr("Each can have a home screen of their own, with the apps and times you choose. There is no shop on it, and they cannot add apps without your PIN. The last page leads you there.") }] : [])]
        const start = next => { window.page = "leaving"; setup.finish(next) }
        const last = [{ label: qsTr("Start"), sign: "check", run: () => start("") }]
        // Nothing is printed on that button of most controllers.
        const middle = pads.buttons.ok && !pads.buttons.home
        return !device.ownHome ? last : last.concat(
            setup.edition === "tv" ? { label: qsTr("Start with the children’s screens"), sign: "people", about: qsTr("Opens the settings where you add each child."), run: () => start("children") } : [],
            { kind: "says", sign: practice.pressed ? "check" : "home", label: middle ? qsTr("Press the middle button") : qsTr("Press Home"), heard: practice.pressed,
              about: practice.pressed ? qsTr("That works") : qsTr("It brings you back to the home screen from everywhere.") + (things.tvRemote ? "\n" + qsTr("On the TV’s own remote, hold Back instead.") : "") },
            { kind: "says", sign: practice.held ? "check" : "settings", label: middle ? qsTr("Hold the middle button") : qsTr("Hold Home"), heard: practice.held,
              about: practice.held ? qsTr("That works") : qsTr("For sound, networks and turning off, also while something plays.") },
            // Or a phone finds no TV, and nothing there says why.
            pages.includes("phones") && !skips("phones") && !casting.on ? { kind: "says", sign: "phone", label: qsTr("To cast from a phone"), about: qsTr("First open “Cast to this TV” on the home screen.") } : [],
            { kind: "says", sign: "info", label: pads.buttons.more ? qsTr("Press %1 on an app").arg(pads.buttons.more) : qsTr("Hold OK on an app"), about: qsTr("For more that you can do with it.") },
            { kind: "says", sign: "offline", label: qsTr("Without the internet"), about: qsTr("What is on this device goes on working: your own photos, films and music, and apps that need no internet.") },
            { kind: "says", sign: "globe", label: qsTr("What it sends by itself"), about: qsTr("It asks for updates and the time, and whether the internet works. It sends no name and nothing about what you do. The servers see your internet address, as every website does.") })
    }
    /// The first line goes on, so whoever reads well presses OK once.
    function lookLines() {
        const list = [{ label: qsTr("Continue"), sign: "check", run: () => window.go(1) }]
        for (const [size, name] of [[1, qsTr("Normal")], [1.2, qsTr("Large")], [1.4, qsTr("Larger")], [1.6, qsTr("Largest")]])
            list.push({ kind: "choice", label: name, letters: size / device.size, value: device.size === size, run: () => device.size = size })
        // Plasma has colours of its own, and sets them in its settings.
        if (setup.edition === "tv")
            list.push({ kind: "switch", label: qsTr("High contrast"), sign: "contrast", about: qsTr("White on black, with a line around what can be chosen."), value: device.contrast, run: () => device.contrast = !device.contrast })
        if (window.canRead)
            list.push({ kind: "switch", label: qsTr("Read the screen aloud"), sign: "sound", about: setup.edition === "tv" ? qsTr("Here and in the quick menu. Apps have to do it themselves.") : qsTr("With the screen reader Orca, also in apps."), value: aloud.on, run: () => aloud.on = !aloud.on })
        // Who has changed something down here is not sent all the way up.
        return [...list, { label: qsTr("Continue"), sign: "check", run: () => window.go(1) }]
    }
    function cast(always) {
        if (casting.choose(always)) go(1)
        else { trouble = qsTr("This could not be kept. The storage may be full."); turned.restart() }
    }
    OnTv { id: onTv; country: setup.country; language: setup.language }
    /// The names are those of the home screen's tiles.
    function watchLines() {
        const on = [{ label: qsTr("Continue"), sign: "check", run: () => window.go(1) }]
        const chinese = onTv.inChinese.map(one => [one.id, one.name, one.sign, one.about])
        const all = [...chinese, onTv.news ? ["tvnews", qsTr("News on TV"), "news", onTv.news[0]] : null, onTv.tube ? ["youtube", "YouTube", "film", ""] : null,
            onTv.films ? ["freetv", qsTr("TV: films and series"), "screen", "Pluto TV"] : null,
            onTv.daytime ? ["daytime", qsTr("Game shows, soaps"), "people", "Pluto TV"] : null, ["io.github.oncrumpet.radio", qsTr("Listen"), "music", qsTr("Radio, podcasts and your own music")], ["news", qsTr("News on the radio"), "sound", ""]]
        // Two tiles, which go when the game is there. The home screen leaves out what does not run on this device.
        const both = ["com.valvesoftware.Steam", "net.supertuxkart.SuperTuxKart"], wanted = both.some(id => device.liked.includes(id))
        const games = { kind: "switch", label: qsTr("Games"), sign: "controller", about: qsTr("Some to add, in Crumpet Market."), value: wanted, run: () => both.forEach(id => device.like(id, !wanted)) }
        return [...on, ...all.filter(one => one).map(([id, label, sign, about]) =>
            ({ kind: "switch", label: label, sign: sign, about: about, value: device.liked.includes(id), run: () => device.like(id, !device.liked.includes(id)) })), games, ...on]
    }
    function deviceLines() {
        const kinds = ({ keyboard: qsTr("Keyboard"), mouse: qsTr("Mouse"), controller: qsTr("Controller"), touch: qsTr("Touch screen") })
        const list = [{ label: qsTr("Continue"), sign: "check", run: () => window.go(1) }]
        for (const one of things.plugged)
            list.push({ kind: "says", label: kinds[one.kind], about: one.name, sign: one.kind === "touch" ? "screen" : one.kind })
        if (!bluetooth.on) return list.concat({ label: qsTr("Turn on Bluetooth"), sign: "headphones", run: () => bluetooth.turn(true) })
        for (const one of bluetooth.devices) {
            if (one.paired && one.connected) list.push({ kind: "says", label: one.name, about: qsTr("Connected"), sign: one.sign })
            else if (one.paired || one.useful) list.push({ label: one.name, sign: one.sign, about: bluetooth.busy === one.id ? qsTr("Connecting…") : "",
                run: () => { window.trouble = ""; if (bluetooth.busy === one.id) bluetooth.giveUp(); else if (!bluetooth.busy) bluetooth.connectTo(one.id) } })
        }
        list.push({ kind: "says", sign: "nearby", label: qsTr("Looking for more"), about: qsTr("Set the remote, controller or headphones to pair. It is often a button that is held until a light blinks.") })
        return list
    }
    function pose(what) { question = what; turn() }
    /// A computer has a keyboard, so its lock screen takes more than digits.
    readonly property bool letters: page === "lock" && setup.edition === "desk"
    /// As it is typed in again, from paper. The first sign keeps the order in a language that is read from the right.
    function inGroups(key) { return "\u200e" + key.replace(/(.{5})(?=.)/g, "$1 ") }
    /// Twice, as nobody sees what they type.
    function askPin(first) {
        trouble = ""
        keyboard.from = lines
        const files = page === "files"
        keyboard.ask({ title: files ? first ? qsTr("The same start code once more") : qsTr("The new start code, 10 digits or more") : letters ? first ? qsTr("The same password once more") : qsTr("The new password, 4 characters or more") : first ? qsTr("The same PIN once more") : qsTr("The new PIN, 4 digits or more"), secret: true, pad: !letters, leads: letters, least: files ? 10 : 4, finish: qsTr("Done"), done: pin => {
            if (!first) window.askPin(pin)
            else if (first !== pin) { window.trouble = qsTr("Those were not the same. Try again."); turned.restart() }
            else protect("ask", pin)
        } })
    }
    function sign(strength) { return strength > 66 ? "wifi-3" : strength > 33 ? "wifi-2" : "wifi-1" }
    function join(name, wrong) {
        keyboard.from = lines
        keyboard.ask({ title: wrong ? qsTr("That did not work. The password of %1 again").arg(name) : qsTr("The password of %1").arg(name),
                       secret: true, least: 8, done: password => network.join(name, password) })
    }
    function networkLines() {
        const list = []
        if (network.kind !== "none")
            list.push({ label: qsTr("Continue"), sign: "check", about: network.kind === "cable" ? qsTr("Connected by cable") : qsTr("Connected to %1").arg(network.name), run: () => window.go(1) })
        if (network.hasWifi && !network.wifiOn)
            list.push({ label: qsTr("Turn on Wi-Fi"), sign: "wifi-3", run: () => network.wifiOn = true })
        for (const one of network.networks) {
            if (one.used) continue
            const busy = network.joining === one.name
            list.push({ label: one.name, sign: window.sign(one.strength), kind: one.cannot ? "says" : "",
                about: one.cannot ? qsTr("This one needs more than a password. Add it later.") : busy ? qsTr("Connecting…") : "",
                run: () => { if (network.joining) return; if (one.locked && !one.known) window.join(one.name, false); else network.join(one.name, "") } })
        }
        if (network.kind === "none") {
            if (!network.networks.length)
                list.push({ kind: "says", label: network.hasWifi ? qsTr("Looking for networks…") : qsTr("There is no Wi-Fi here. You can plug in a cable.") })
            list.push({ label: qsTr("Continue without a network"), kind: "go", run: () => window.go(1) })
        }
        return list
    }

    Connections {
        target: network
        function onCouldNotJoin(name, why, wrongPassword) { if (window.page !== "network") return; if (wrongPassword) window.join(name, true); else window.trouble = why }
        function onChanged() {
            if (network.joining) window.trouble = ""
            // Joined: the remote goes to "Continue", which has just come at the top.
            const now = network.kind + network.name
            if (window.page === "network" && now !== window.connection && network.kind !== "none") Qt.callLater(() => { if (window.page === "network" && !keyboard.visible) window.start() })
            window.connection = now
        }
    }
    Connections { target: setup; function onRecoveryKey(key) { window.recovery = key }
        function onIsProtected() { window.answering = false; window.go(1) } function onCouldNotProtect(why) { window.answering = false; turned.restart(); onCouldNot(why === "A password needs 4 to 64 characters that can be typed." ? qsTr("A password needs 4 to 64 characters that can be typed.")
            : why === "That code is too easy to guess." ? qsTr("That code is too easy to guess.") : why) } function onCouldNot(why) { window.trouble = qsTr("This could not be saved: %1").arg(why) } }
    Connections {
        target: bluetooth
        function onAsks(kind, name, code) {
            if (window.question) window.pose(null)
            if (keyboard.visible && window.page === "devices") keyboard.hide()
            const no = () => { window.pose(null); bluetooth.answer("") }
            const stop = () => { window.pose(null); bluetooth.giveUp() }
            if (!kind) return
            if (window.page !== "devices") bluetooth.answer("")
            else if (kind === "same") window.pose({ heading: qsTr("Does %1 show %2?").arg(name).arg(code), about: "", no: no, lines: [
                { label: qsTr("Yes, connect"), sign: "check", run: () => { window.pose(null); bluetooth.answer("yes") } }, { label: qsTr("No"), sign: "close", run: no }] })
            else if (kind === "type") window.pose({ heading: code, about: qsTr("Type this on %1, then press Enter there. It waits half a minute.").arg(name), no: stop, lines: [
                { label: qsTr("Stop connecting"), sign: "close", run: stop }] })
            else {
                keyboard.from = lines
                keyboard.ask({ title: qsTr("The code of %1. It is on its screen or in its manual, often 0000").arg(name), least: 1, digits: true, finish: qsTr("Done"),
                               no: () => bluetooth.answer(""), done: code => bluetooth.answer(code) })
            }
        }
        function onCouldNotConnect(name, why) { if (window.page === "devices") window.trouble = qsTr("%1 did not connect").arg(name) + ". " + why }
    }
    readonly property bool searching: page === "devices"
    onSearchingChanged: { bluetooth.look(searching); if (!searching && bluetooth.busy) bluetooth.giveUp() }
    // The list guesses how high its lines are, until they are laid out. Without this the chosen one
    // can be out of view, also when larger letters have pushed it there.
    Connections { target: device; function onChanged() { laidOut.restart() } }
    // The second of two quick presses would answer a page that nobody has seen. Some pages also take
    // a moment to come, and what is pressed in it arrives when they are there.
    Timer { id: turned; interval: window.unread }
    Timer { id: laidOut; interval: 50; onTriggered: {
        // With the title over the first one.
        if (lines.list.findIndex(lines.stops) === lines.currentIndex) lines.positionViewAtBeginning()
        else lines.positionViewAtIndex(lines.currentIndex, ListView.Contain)
    } }
    Practice {
        id: practice
        on: window.page === "ready" && device.ownHome
    }
    SoundPage { id: hearing; on: window.page === "sound"; sound: speakers; trial: trialSound; narrator: reader; onFinished: window.go(1) }
    FirstRemote { id: remote; on: window.page === "language" && setup.edition === "tv" && bluetooth.able; plugged: things.plugged.length > 0 }
    // A phone has nothing yet that goes on reading after the setup.
    readonly property bool canRead: (aloud.able || aloud.on || page === "language") && setup.edition !== "phone"
    Offer {
        id: offer
        on: window.page === "language" && window.canRead
        touched: remote.touched
        languages: [...setup.languages.filter(one => one.id === "en"), ...setup.languages.filter(one => one.id !== "en")]
        before: one => remote.helping ? one.help : ""
        onWanted: {
            const here = setup.languages[Math.max(0, lines.currentIndex)]
            reader.first = here.title + ".\n" + here.how
            aloud.on = !aloud.on
        }
    }
    Reader {
        id: reader
        window: window.canRead ? window : null
        // Each language's name by a voice of its own.
        language: window.page === "language" ? setup.languages[Math.max(0, lines.currentIndex)].id : setup.language
    }
    Connections {
        target: pads
        function onHomeButton(down) { remote.touched = true; practice.homeButton(down) }
        function onHomeButtonGone() { practice.letGo() }
    }
    // Networks come and go.
    Timer { interval: 15000; repeat: true; running: window.page === "network" && !network.joining && !keyboard.visible; onTriggered: network.look() }

    Item {
        id: everything
        // The first page is in the language that the remote is on, and so is what says how it works.
        readonly property var spokenTitle: window.page === "language" ? [] : [window.heading, window.about, window.trouble]
        anchors.fill: parent
        LayoutMirroring.enabled: setup.rightToLeft
        LayoutMirroring.childrenInherit: true
        Image { anchors.fill: parent; visible: !Look.contrast; source: "image://glow/d9773e"; sourceSize.width: 640 }

        Column {
            id: words
            objectName: "words"
            spacing: 20 * Look.u
            anchors { left: parent.left; top: parent.top; margins: window.upright ? 48 * Look.u : window.edge }
            // Large letters must not take the place of the list.
            // Nor may many of them reach the button below.
            anchors.topMargin: window.upright ? 96 * Look.u : Math.max(window.edge, Math.min(300 * Look.u, parent.height * 0.28, backButton.y - 32 * Look.u - height))
            width: window.upright ? parent.width - 96 * Look.u : Math.min(660 * Look.u, parent.width * 0.36)
            Row {
                visible: window.page !== "leaving"
                anchors.left: parent.left
                spacing: 12 * Look.u
                Repeater {
                    model: window.pages.length
                    Rectangle {
                        required property int index
                        readonly property bool here: index === window.pages.indexOf(window.page)
                        width: (here ? 44 : 14) * Look.u; height: 14 * Look.u; radius: height / 2
                        color: here ? Look.accent : "#40ffffff"
                        Behavior on width { NumberAnimation { duration: Look.smooth } }
                    }
                }
            }
            Words { width: parent.width; text: window.heading; wrapMode: Text.Wrap; font { pixelSize: 56 * Look.u / Math.sqrt(device.size); weight: Font.Bold } }
            Words { width: parent.width; visible: text !== ""; text: window.about; color: Look.dim; wrapMode: Text.Wrap; font.pixelSize: 28 * Look.u * (window.page === "looks" ? 1.4 / Math.sqrt(device.size) : 1) } // Before it is chosen, also for who needs it larger.
            Words { width: parent.width; visible: text !== ""; text: window.trouble; color: Look.bad; wrapMode: Text.Wrap; font.pixelSize: 26 * Look.u }
            Words { width: parent.width; visible: offer.talking; text: qsTr("Press any button to silence the voice."); color: Look.accent; wrapMode: Text.Wrap; font.pixelSize: 28 * Look.u }
        }
        // Only needed by touch and mouse. A remote and a keyboard have a key for it.
        Rectangle {
            id: backButton
            objectName: "back"
            visible: window.page !== "language" && window.page !== "leaving"
            anchors { left: parent.left; leftMargin: words.anchors.leftMargin; bottom: parent.bottom; bottomMargin: 48 * Look.u }
            width: backWords.width + 100 * Look.u; height: 84 * Look.u; radius: height / 2
            color: "#1affffff"
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Back")
            TapHandler { onTapped: window.back() }
            Row {
                anchors.centerIn: parent
                spacing: 12 * Look.u
                Sign { name: setup.rightToLeft ? "right" : "left"; size: 28 * Look.u; anchors.verticalCenter: parent.verticalCenter }
                Words { id: backWords; text: qsTr("Back") }
            }
        }
        Lines {
            id: lines
            readonly property real side: window.upright ? 48 * Look.u : window.edge
            anchors { right: parent.right; margins: side }
            y: window.upright ? words.y + words.height + 48 * Look.u : window.edge
            height: (window.upright ? backButton.y - 32 * Look.u : parent.height - window.edge) - y
            width: window.upright ? parent.width - 2 * side : parent.width - words.width - 3 * window.edge
            // Nobody looks further down for a language that they do not see, least of all one who
            // cannot read the others. So all of them are in view if they fit, and the last is one press
            // up. On a phone a finger needs higher lines, and moves the list as easily.
            readonly property bool first: window.page === "language" && setup.edition !== "phone"
            readonly property real fits: (height - spacing * (count - 1)) / Math.max(1, count)
            lineHeight: first ? Math.max(36 * Look.u, Math.min(84 * Look.u, fits)) : 84 * Look.u
            snug: first
            round: first && contentHeight <= height + 1
            list: window.linesNow()
            deaf: window.deaf
            onBack: window.back()
            // Before the list hears them.
            Keys.forwardTo: [ears]
            // Letters are for trying the keyboard. What the list has no use for comes here.
            Keys.onReleased: event => {
                if (window.page === "country" && window.all && event.text > " " && lines.leapToLetter(event.text)) event.accepted = true
                if (window.page === "keyboard" && event.text > " " && !press_.isOk(event.key) && !press_.isBack(event.key)) window.typed = (window.typed + event.text).slice(-24)
            }
            Press { id: press_ }
        }
    }

    Item {
        id: ears
        Keys.onPressed: event => {
            remote.touched = true
            event.accepted = practice.keyDown(event)
        }
        Keys.onReleased: event => event.accepted = practice.keyUp(event)
    }
    // A mouse or a finger is someone there as well.
    HoverHandler {
        // Where the pointer is at the start tells nothing.
        property var from: null
        onPointChanged: { if (!from) from = point.position; else if (Math.hypot(point.position.x - from.x, point.position.y - from.y) > 20) remote.touched = true }
    }
    TapHandler { onPressedChanged: remote.touched = true }

    Keyboard { id: keyboard; knows: setup }
    // Its other way out is a key of a remote.
    Rectangle {
        visible: keyboard.visible
        anchors { top: parent.top; right: parent.right; margins: 40 * Look.u }
        width: 92 * Look.u; height: width; radius: width / 2
        color: "#262d3b"
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Back")
        Sign { anchors.centerIn: parent; name: "close"; size: 40 * Look.u }
        TapHandler { onTapped: keyboard.leave() }
    }
    Component.onCompleted: if (setup.languageKnown) go(1); else start()
}
