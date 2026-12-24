// The settings: a list of subjects, and a page for each.
import QtQuick
import "../ui"

Rectangle {
    id: page
    signal ask(var what)
    signal tell(string title, string text)
    property var pad                   // PinPad.qml
    property bool shown: false
    property string section: ""
    property string region: ""         // of the time zones being chosen from, or "?" for the regions
    color: Look.ground
    visible: opacity > 0
    opacity: shown ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Look.quick } }

    readonly property var sections: [
        { name: "network", label: qsTr("Network"), sign: "wifi-3", about: network.kind === "none" ? qsTr("Not connected") : network.kind === "cable" ? qsTr("Connected by cable") : network.name },
        { name: "sound", label: qsTr("Sound"), sign: "sound", about: sound.works ? sound.volume + "%" : qsTr("Nothing here can play sound") },
        { name: "screen", label: qsTr("Screen"), sign: "sun", about: qsTr("Brightness, size of words") },
        ...(pin.can ? [{ name: "lock", label: qsTr("Lock screen"), sign: "lock", about: pin.on ? qsTr("Asks for a PIN") : qsTr("Opens with a swipe") }] : []),
        { name: "time", label: qsTr("Date and time"), sign: "clock", about: device.zone.split("/").pop().replace(/_/g, " ") },
        { name: "home", label: qsTr("Home screen"), sign: "home", about: qsTr("Make it yours, or go back to Plasma Mobile") },
        { name: "system", label: qsTr("Updates and system"), sign: "update", about: device.version }
    ]
    function show(name) { region = ""; section = name || ""; shown = true; opened() }
    function hide() { shown = false }
    function opened() { if (section === "network") network.look(); list.positionViewAtBeginning() }
    function back() {
        if (region === "?") region = ""
        else if (region) region = "?"
        else if (section) section = ""
        else hide()
        list.positionViewAtBeginning()
    }
    readonly property var lines: section === "network" ? networkLines() : section === "sound" ? soundLines() : section === "screen" ? screenLines()
        : section === "lock" ? lockLines() : section === "time" ? timeLines() : section === "home" ? homeLines() : section === "system" ? systemLines()
        : sections.map(s => ({ kind: "go", label: s.label, about: s.about, sign: s.sign, run: () => { section = s.name; opened() } }))

    function strengthSign(strength) { return strength > 66 ? "wifi-3" : strength > 33 ? "wifi-2" : "wifi-1" }
    function join(name, wrong) {
        ask({ title: wrong ? qsTr("That did not work. The password of %1 again").arg(name) : qsTr("The password of %1").arg(name),
              field: { secret: true, least: 8, label: qsTr("Join"), does: password => network.join(name, password) } })
    }
    function networkLines() {
        const lines = []
        if (network.kind === "cable") lines.push({ kind: "says", sign: "cable", label: qsTr("Connected by cable"), about: network.address ? qsTr("Address %1").arg(network.address) : "" })
        if (!network.hasWifi) { lines.push({ kind: "says", sign: "offline", label: qsTr("This phone has no Wi-Fi that works.") }); return lines }
        lines.push({ kind: "switch", label: qsTr("Wi-Fi"), sign: "wifi-3", value: network.wifiOn, run: () => network.wifiOn = !network.wifiOn, about: network.kind === "wifi" && network.address ? qsTr("Address %1").arg(network.address) : "" })
        if (!network.wifiOn) return lines
        lines.push({ kind: "head", label: network.networks.length ? qsTr("Networks") : qsTr("Looking for networks") })
        for (const n of network.networks)
            lines.push({ kind: "choice", label: n.name, value: n.used, sign: strengthSign(n.strength),
                says: network.joining === n.name ? qsTr("Connecting") : n.used ? "" : n.known ? qsTr("Saved") : n.locked || n.cannot ? "" : qsTr("Open to anyone"),
                run: () => {
                    if (n.known) ask({ title: n.name, choices: [
                        ...(n.used ? [] : [{ label: qsTr("Connect"), sign: "wifi-3", run: () => network.join(n.name, "") }]),
                        { label: qsTr("Forget it"), sign: "delete", about: qsTr("Its password is needed again after that."), run: () => network.forget(n.name) }] })
                    else if (n.cannot) ask({ title: qsTr("%1 cannot be joined here yet").arg(n.name), text: qsTr("It is of a kind that needs more than a password, or that is too old to be safe."), choices: [{ label: qsTr("All right") }] })
                    else if (n.locked) join(n.name, false)
                    else network.join(n.name, "")
                } })
        return lines
    }
    function soundLines() {
        if (!sound.works) return [{ kind: "says", sign: "silent", label: qsTr("Nothing here can play sound") }]
        const lines = [
            { kind: "slider", label: qsTr("Volume"), sign: "sound", says: sound.volume + "%", value: sound.volume, change: value => sound.set(value) },
            { kind: "switch", label: qsTr("Sound off"), sign: "silent", value: sound.muted, run: () => sound.mute() },
            { kind: "head", label: qsTr("Where it plays") }]
        for (const o of sound.outputs) lines.push({ kind: "choice", label: o.name, value: o.used, run: () => sound.use(o.id) })
        return lines
    }
    function screenLines() {
        const lines = []
        if (lights.hasScreen) lines.push({ kind: "slider", label: qsTr("Brightness"), sign: "sun", says: lights.screen + "%", value: lights.screen, change: value => lights.screen = value })
        lines.push({ kind: "head", label: qsTr("Size of words and pictures, on the home screen") })
        for (const [size, label] of [[0.9, qsTr("Smaller")], [1, qsTr("Usual")], [1.1, qsTr("Larger")], [1.2, qsTr("Very large")]])
            lines.push({ kind: "choice", label: label, value: Math.abs(device.size - size) < 0.04, run: () => device.size = size })
        lines.push({ kind: "head", label: "" }, { kind: "switch", label: qsTr("Less movement"), about: qsTr("Things change at once instead of sliding."), value: device.calm, run: () => device.calm = !device.calm })
        return lines
    }
    function lockLines() {
        const lines = [{ kind: "switch", label: qsTr("Ask for a PIN"), sign: "lock", value: pin.on, about: pin.on ? "" : qsTr("Without one, whoever has this phone can open it with a swipe."),
            run: () => pin.on ? withOldPin(qsTr("Your PIN, to turn it off"), old => pin.choose("", old)) : newPin("") }]
        if (pin.on) lines.push({ kind: "go", label: qsTr("Change the PIN"), sign: "keys", run: () => withOldPin(qsTr("Your PIN as it is now"), old => newPin(old)) })
        return lines
    }
    function withOldPin(title, does, trouble) { again = why => withOldPin(title, does, why); pad.ask({ title: title, trouble: trouble, does: does }) }
    function newPin(old, trouble) {
        pad.ask({ title: qsTr("Choose a PIN"), text: qsTr("At least 4 digits. If you forget it, only erasing the phone helps."), trouble: trouble, does: first =>
            pad.ask({ title: qsTr("The same PIN again"), does: second => { if (first === second) pin.choose(first, old); else newPin(old, qsTr("Those were not the same.")) } }) })
    }
    property var again: null           // asks for the old PIN once more, when it was wrong
    Connections {
        target: pin
        function onChosen(trouble) {
            const ask = page.again
            if (!trouble) { page.again = null; page.pad.done() }
            else if (ask && pin.on) ask(trouble)
            else page.newPin("", trouble)
        }
    }
    function timeLines() {
        if (region === "?") return device.regions().map(r => ({ kind: "go", label: r, run: () => { region = r; list.positionViewAtBeginning() } }))
        if (region) return device.zonesIn(region).map(z => ({ kind: "choice", label: z.name, says: z.time, value: z.id === device.zone, run: () => { device.setZone(z.id); region = ""; list.positionViewAtBeginning() } }))
        return [
            { kind: "says", label: device.time, about: device.date, sign: "clock" },
            { kind: "go", label: qsTr("Time zone"), says: device.zone.split("/").pop().replace(/_/g, " "), run: () => region = "?" },
            { kind: "switch", label: qsTr("12-hour clock"), value: device.halfDays, run: () => device.halfDays = !device.halfDays }]
    }
    function homeLines() {
        return [
            { kind: "go", label: qsTr("Go back to Plasma Mobile"), about: qsTr("KDE's interface for phones. You can return from there."), sign: "restart",
              run: () => ask({ title: qsTr("Go back to Plasma Mobile?"), text: qsTr("Open apps are closed. To return, open “Crumpet's own home screen” there."), choices: [
                  { label: qsTr("Go back"), sign: "restart", run: () => power.usePlasma() }, { label: qsTr("Stay here"), sign: "home" }] }) },
            { kind: "head", label: qsTr("Make it yours") },
            { kind: "says", label: qsTr("Every page is a plain file"), about: qsTr("Copy one from /usr/share/crumpet-home/phone to ~/.local/share/crumpet-home/phone and change it. If it does not work, the original is used.") }]
    }
    function systemLines() {
        const lines = [{ kind: "says", label: device.version, sign: "info" }]
        const states = {
            idle: { label: qsTr("Look for an update"), about: device.updateSays, run: () => device.checkForUpdate() },
            checking: { kind: "says", label: qsTr("Looking for an update") },
            available: { label: qsTr("Install version %1").arg(device.updateVersion), about: qsTr("You can go on using the phone. It starts with the next restart."), run: () => device.installUpdate() },
            installing: { kind: "says", label: qsTr("Installing version %1").arg(device.updateVersion), says: device.updateDone + "%" },
            restart: { label: qsTr("Restart into version %1").arg(device.updateVersion), about: qsTr("If it does not work, this phone goes back by itself."), run: () => device.restart() },
            failed: { label: qsTr("Try again"), about: device.updateSays, run: () => device.checkForUpdate() }
        }
        if (states[device.update]) lines.push(Object.assign({ sign: "update" }, states[device.update]))
        return lines
    }
    Connections {
        target: network
        function onCouldNotJoin(name, why, wrongPassword) {
            if (!page.shown || !windows.atHome) page.tell(qsTr("%1 could not be joined").arg(name), why)
            else if (wrongPassword) page.join(name, true)
            else page.ask({ title: qsTr("%1 could not be joined").arg(name), text: why, choices: [{ label: qsTr("All right") }] })
        }
    }
    // Networks come and go. While they are on the screen, look again now and then.
    Timer { interval: 15000; repeat: true; running: page.shown && page.section === "network" && windows.atHome; onTriggered: network.look() }

    MouseArea { anchors.fill: parent }
    Item {
        id: head
        width: parent.width; height: 76 * Look.u
        Rectangle {
            x: 12 * Look.u; anchors.verticalCenter: parent.verticalCenter
            width: 44 * Look.u; height: width; radius: width / 2; color: back.pressed ? "#24ffffff" : "transparent"
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Back")
            Sign { anchors.centerIn: parent; name: "left"; size: 24 * Look.u }
            TapHandler { id: back; onTapped: page.back() }
        }
        Words {
            anchors { left: parent.left; leftMargin: 64 * Look.u; right: parent.right; rightMargin: 20 * Look.u; verticalCenter: parent.verticalCenter }
            text: page.region && page.region !== "?" ? page.region : page.region ? qsTr("Time zone") : page.section ? page.sections.find(s => s.name === page.section).label : qsTr("Settings")
            font { pixelSize: 26 * Look.u; weight: Font.Bold; letterSpacing: -0.4 * Look.u }
        }
    }
    Choices {
        id: list
        anchors { top: head.bottom; bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
        width: Math.min(parent.width - 32 * Look.u, 560 * Look.u)
        list: page.lines
    }
}
