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
    // Upright, letters are as large as a phone shows them. The keys of the keyboard are made for a
    // wide screen, and ten of them have to fit beside each other.
    Binding {
        target: Look
        property: "lines"
        value: !window.upright ? Math.min(window.height, window.width * 9 / 16) : keyboard.visible ? window.width : window.width * 1.5
    }

    readonly property var pages: ["language", "country", "zone", "keyboard", "network", "lock", "protection", "ready"].filter(one => !(
        // A phone has its keyboard on the screen, and only a phone locks that.
        one === "keyboard" && setup.edition === "phone" || one === "lock" && setup.edition !== "phone" || cannotAsk(one)))
    property string page: "language"
    property bool all: false            // of the countries, or of the keyboards
    property string typed: ""           // to try the keyboard with
    property string trouble: ""
    property string connection: network.kind + network.name

    function cannotAsk(name) { return (name === "lock" || name === "protection") && !setup.canProtect(name) }
    /// What was chosen on the pages before decides this, so it is asked each time.
    function skips(name) { return name === "zone" ? setup.zones().length < 2 : cannotAsk(name) }
    function go(by) {
        let at = pages.indexOf(page) + by
        while (at > 0 && skips(pages[at])) at += by
        if (at >= 0) open(pages[at])
    }
    function open(name) {
        trouble = typed = ""
        all = false
        page = name
        if (name === "network") network.look()
        // What was chosen may be in the long list only.
        const chosen = name === "country" ? setup.country : name === "keyboard" ? setup.keyboard : ""
        if (chosen && !lines.list.some(line => line.id === chosen)) all = true
        start()
    }
    /// The remote starts on what was chosen before, or else on what most people will want.
    function start() {
        lines.toFirst()
        const chosen = ({ language: setup.language, country: setup.country, zone: setup.zone, keyboard: setup.keyboard })[page]
        let at = chosen ? lines.list.findIndex(line => line.id === chosen) : -1
        if (at < 0) at = lines.list.findIndex(line => line.likely)
        if (at > 0) lines.currentIndex = lines.stay = at
        lines.forceActiveFocus()
    }
    function back() {
        if (all) { all = false; start() }
        else if (page !== "language") go(-1)
    }

    readonly property string heading: {
        // In the language that the remote is on, for who cannot read the one it starts with.
        if (page === "language") return setup.languages[Math.max(0, lines.currentIndex)].title
        return ({
            country: qsTr("Where do you live?"), zone: qsTr("What time is it where you are?"), keyboard: qsTr("Choose your keyboard"),
            network: qsTr("Connect to the internet"), ready: qsTr("All set"),
            lock: qsTr("Lock the screen with a PIN?"), protection: qsTr("Protect this device with a PIN?") })[page]
    }
    readonly property string about: ({
        language: "", country: qsTr("This decides how dates, times and prices look."), zone: qsTr("Choose a city with the same time as yours."),
        keyboard: typed ? qsTr("Try it: %1").arg(typed) : qsTr("If you have none, take the first one."),
        network: "", lock: "", protection: qsTr("It is for changes to the system itself. Apps and updates never need it."), 
        // The TV's own settings do not have all of it yet, so nothing is promised there.
        ready: setup.edition === "tv" ? "" : qsTr("You can change all of this later in the settings.") })[page]

    function linesNow() {
        if (page === "language") return setup.languages.map(one => ({ id: one.id, label: one.name, run: () => { setup.setLanguage(one.id); window.go(1) } }))
        if (page === "country") {
            const list = setup.countries(all).map(one => ({ id: one.id, label: one.name, run: () => { setup.setCountry(one.id); window.go(1) } }))
            if (!all) list.push({ label: qsTr("Another country"), kind: "go", run: () => { all = true; window.start() } })
            return list
        }
        if (page === "zone") return setup.zones().map(one => ({ id: one.id, likely: one.likely === true, label: one.name, about: (one.others || []).join(", "), says: one.time, run: () => { setup.setZone(one.id); window.go(1) } }))
        if (page === "keyboard") {
            const list = setup.keyboards(all).map(one => ({ id: one.id, label: one.name, run: () => { setup.setKeyboard(one.id); window.go(1) } }))
            if (!all) list.push({ label: qsTr("Another keyboard"), kind: "go", run: () => { all = true; window.start() } })
            return list
        }
        if (page === "network") return networkLines()
        if (page === "lock") return [
            { label: qsTr("Ask for a PIN"), sign: "lock", about: qsTr("Each time the phone is woken up."), run: () => window.askPin("") },
            { label: qsTr("Don't ask"), about: qsTr("Whoever picks up the phone can then use it."), run: () => setup.protect(page, "open", "") }]
        if (page === "protection") return [
            { label: qsTr("Ask for a PIN"), sign: "lock", about: qsTr("Before the system is changed, taken back a version or erased. If you forget the PIN, you can only erase the device."), run: () => window.askPin("") },
            { label: qsTr("Don't ask"), about: qsTr("Any program you run could then change or erase the system."), run: () => setup.protect(page, "open", "") }]
        return [{ label: qsTr("Start"), sign: "check", run: () => setup.finish() }]
    }
    /// Twice, as nobody sees what they type.
    function askPin(first) {
        trouble = ""
        keyboard.from = lines
        keyboard.ask({ title: first ? qsTr("The same PIN once more") : qsTr("The new PIN, 4 digits or more"), secret: true, digits: true, least: 4, finish: qsTr("Done"), done: pin => {
            if (!/^[0-9]+$/.test(pin)) window.trouble = qsTr("A PIN has only digits.")
            else if (!first) window.askPin(pin)
            else if (first !== pin) window.trouble = qsTr("Those were not the same. Try again.")
            else setup.protect(page, "ask", pin)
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
    Connections { target: setup; function onIsProtected() { window.go(1) } function onCouldNot(why) { window.trouble = qsTr("This could not be saved: %1").arg(why) } }
    // Networks come and go.
    Timer { interval: 15000; repeat: true; running: window.page === "network" && !network.joining && !keyboard.visible; onTriggered: network.look() }

    Item {
        id: everything
        anchors.fill: parent
        LayoutMirroring.enabled: setup.rightToLeft
        LayoutMirroring.childrenInherit: true
        Image { anchors.fill: parent; source: "image://glow/d9773e"; sourceSize.width: 640 }

        Column {
            id: words
            spacing: 20 * Look.u
            anchors { left: parent.left; top: parent.top; margins: window.upright ? 48 * Look.u : Look.side }
            anchors.topMargin: window.upright ? 96 * Look.u : 300 * Look.u
            width: window.upright ? parent.width - 96 * Look.u : 660 * Look.u
            Row {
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
            Words { width: parent.width; text: window.heading; wrapMode: Text.Wrap; font { pixelSize: 56 * Look.u; weight: Font.Bold } }
            Words { width: parent.width; visible: text !== ""; text: window.about; color: Look.dim; wrapMode: Text.Wrap; font.pixelSize: 28 * Look.u }
            Words { width: parent.width; visible: text !== ""; text: window.trouble; color: Look.bad; wrapMode: Text.Wrap; font.pixelSize: 26 * Look.u }
        }
        // Only needed by touch and mouse. A remote and a keyboard have a key for it.
        Rectangle {
            id: backButton
            visible: window.page !== "language"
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
            readonly property real side: window.upright ? 48 * Look.u : Look.side
            // Its lines are not made to be mirrored, and Arabic words go to the right by themselves.
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true
            anchors { right: window.upright || !setup.rightToLeft ? parent.right : undefined; left: window.upright || !setup.rightToLeft ? undefined : parent.left; margins: side }
            y: window.upright ? words.y + words.height + 48 * Look.u : Look.side
            height: (window.upright ? backButton.y - 32 * Look.u : parent.height - Look.side) - y
            width: window.upright ? parent.width - 2 * side : parent.width - words.width - 3 * Look.side
            list: window.linesNow()
            onBack: window.back()
            // Letters are for trying the keyboard. What the list has no use for comes here.
            Keys.onReleased: event => {
                if (window.page === "keyboard" && event.text > " " && !press_.isOk(event.key) && !press_.isBack(event.key)) window.typed = (window.typed + event.text).slice(-24)
            }
            Press { id: press_ }
        }
    }

    Keyboard { id: keyboard }
    // Its other ways out are keys of a remote.
    Row {
        visible: keyboard.visible
        anchors { top: parent.top; right: parent.right; margins: 40 * Look.u }
        spacing: 24 * Look.u
        Repeater {
            model: ["eye", "close"]
            Rectangle {
                required property string modelData
                width: 92 * Look.u; height: width; radius: width / 2
                color: modelData === "eye" && keyboard.seen ? Look.deepAccent : "#262d3b"
                Sign { anchors.centerIn: parent; name: parent.modelData; size: 40 * Look.u }
                TapHandler { onTapped: if (parent.modelData === "eye") keyboard.seen = !keyboard.seen; else keyboard.hide() }
            }
        }
    }
    Component.onCompleted: start()
}
