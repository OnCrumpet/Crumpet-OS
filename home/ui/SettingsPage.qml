import QtQuick

FocusScope {
    id: page
    signal back
    signal ask(var what)
    signal type(var what)
    signal tell(string title, string text)
    property bool typing: false
    property string section: "network"
    property string region: ""         // of the time zones being chosen from, or "?" for the regions

    readonly property var sections: [
        { name: "network", label: qsTr("Network"), sign: "wifi-3" },
        { name: "sound", label: qsTr("Sound"), sign: "sound" },
        { name: "picture", label: qsTr("Picture"), sign: "screen" },
        { name: "time", label: qsTr("Date and time"), sign: "clock" },
        { name: "home", label: qsTr("Home screen"), sign: "home" },
        { name: "system", label: qsTr("Updates and system"), sign: "update" }
    ]
    readonly property var lines: section === "network" ? networkLines() : section === "sound" ? soundLines() : section === "picture" ? pictureLines()
        : section === "time" ? timeLines() : section === "home" ? homeLines() : systemLines()

    function show(name) {
        section = name || "network"
        region = ""
        left.currentIndex = left.stay = sections.findIndex(s => s.name === section)
        opened()
        if (name) { right.toFirst(); right.forceActiveFocus() } else left.forceActiveFocus()
    }
    function opened() {
        if (section === "network") network.look()
        if (section === "picture") device.readPicture()
        if (section === "system") device.readSystem()
    }

    function strengthSign(strength) { return strength > 66 ? "wifi-3" : strength > 33 ? "wifi-2" : "wifi-1" }
    function join(name, wrong) {
        type({ title: wrong ? qsTr("That did not work. The password of %1 again").arg(name) : qsTr("The password of %1").arg(name),
               secret: true, least: 8, done: password => network.join(name, password) })
    }
    function networkLines() {
        const lines = [{ kind: "says", sign: network.kind === "cable" ? "cable" : network.kind === "wifi" ? strengthSign(network.strength) : "offline",
            label: network.kind === "none" ? qsTr("Not connected") : network.kind === "cable" ? qsTr("Connected by cable") : qsTr("Connected to %1").arg(network.name),
            about: network.address ? qsTr("Address %1").arg(network.address) : "" }]
        if (!network.hasWifi) {
            lines.push({ kind: "says", label: qsTr("This device has no Wi-Fi that works."), about: "" })
            return lines
        }
        lines.push({ kind: "switch", label: qsTr("Wi-Fi"), value: network.wifiOn, run: () => network.wifiOn = !network.wifiOn })
        if (network.wifiOn) {
            lines.push({ kind: "head", label: network.networks.length ? qsTr("Networks") : qsTr("Looking for networks") })
            for (const n of network.networks)
                lines.push({ kind: "choice", label: n.name, value: n.used, sign: strengthSign(n.strength),
                    says: network.joining === n.name ? qsTr("Connecting") : n.used ? qsTr("Connected") : n.known ? qsTr("Saved") : n.locked || n.cannot ? "" : qsTr("Open to anyone"),
                    run: () => {
                        if (n.known) ask({ title: n.name, choices: [
                            ...(n.used ? [] : [{ label: qsTr("Connect"), sign: "wifi-3", run: () => network.join(n.name, "") }]),
                            { label: qsTr("Forget it"), sign: "delete", about: qsTr("Its password is needed again after that."), run: () => network.forget(n.name) }] })
                        else if (n.cannot) ask({ title: qsTr("%1 cannot be joined here yet").arg(n.name), text: qsTr("It is of a kind that needs more than a password, or that is too old to be safe."), choices: [{ label: qsTr("All right") }] })
                        else if (n.locked) join(n.name, false)
                        else network.join(n.name, "")
                    } })
        }
        return lines
    }
    function soundLines() {
        if (!sound.works) return [{ kind: "says", sign: "silent", label: qsTr("Nothing here can play sound") }]
        const lines = [
            { kind: "slider", label: qsTr("Volume"), sign: "sound", value: sound.volume, change: by => sound.step(by * 5) },
            { kind: "switch", label: qsTr("Sound off"), sign: "silent", value: sound.muted, run: () => sound.mute() },
            { kind: "head", label: qsTr("Where it plays") }]
        for (const o of sound.outputs) lines.push({ kind: "choice", label: o.name, value: o.used, run: () => sound.use(o.id) })
        return lines
    }
    function pictureLines() {
        const lines = [
            { kind: "slider", label: qsTr("Size of words and pictures"), sign: "screen", about: qsTr("On the home screen"), value: (device.size - 0.8) / 0.5 * 100, says: Math.round(device.size * 100) + "%",
              change: by => device.size = Math.max(0.8, Math.min(1.3, Math.round((device.size + by * 0.1) * 10) / 10)) },
            { kind: "head", label: device.screen ? qsTr("Resolution of %1").arg(device.screen) : qsTr("Resolution") }]
        for (const m of device.modes) lines.push({ kind: "choice", label: m.name, value: m.used, says: m.best ? qsTr("The screen's own") : "", run: () => device.setMode(m.id) })
        return lines
    }
    function timeLines() {
        if (region === "?") return device.regions().map(r => ({ kind: "go", label: r, run: () => { region = r; right.toFirst() } }))
        if (region) return device.zonesIn(region).map(z => ({ kind: "choice", label: z.name, says: z.time, value: z.id === device.zone, run: () => { device.setZone(z.id); region = ""; right.toFirst() } }))
        return [
            { kind: "says", label: device.time, about: device.date, sign: "clock" },
            { kind: "go", label: qsTr("Time zone"), says: device.zone.split("/").pop().replace(/_/g, " "), run: () => { region = "?"; right.toFirst() } },
            { kind: "switch", label: qsTr("12-hour clock"), value: device.halfDays, run: () => device.halfDays = !device.halfDays }]
    }
    function homeLines() {
        return [
            { kind: "switch", label: qsTr("Less movement"), about: qsTr("Things change at once instead of sliding."), value: device.calm, run: () => device.calm = !device.calm },
            { kind: "switch", label: qsTr("Show system tools"), about: qsTr("A last row with the programs that came with the system. Most need a mouse."), value: device.showTools, run: () => device.showTools = !device.showTools },
            { kind: "go", label: qsTr("Go back to Plasma Bigscreen"), about: qsTr("KDE's home screen for TVs. You can return from there."), sign: "restart",
              run: () => ask({ title: qsTr("Go back to Plasma Bigscreen?"), text: qsTr("Open apps are closed. To return, open “Crumpet's own home screen” there."), choices: [
                  { label: qsTr("Go back"), run: () => device.useBigscreen() }, { label: qsTr("Stay here") }] }) },
            { kind: "head", label: qsTr("Make it yours") },
            { kind: "says", label: qsTr("Every page is a plain file"), about: qsTr("Copy one from /usr/share/crumpet-home/ui to ~/.local/share/crumpet-home/ui and change it. If it does not work, the original is used.") }]
    }
    function systemLines() {
        const lines = [{ kind: "says", label: device.version, sign: "info" }]
        const states = {
            idle: { label: qsTr("Look for an update"), about: device.updateSays || device.looked, run: () => device.checkForUpdate() },
            busy: { kind: "says", label: qsTr("The system is being changed"), about: qsTr("This can be an update that comes by itself. Nothing restarts without you.") },
            checking: { kind: "says", label: qsTr("Looking for an update") },
            available: { label: qsTr("Install version %1").arg(device.updateVersion), about: qsTr("You can go on watching. It starts with the next restart."), run: () => device.installUpdate() },
            installing: { kind: "says", label: device.updateVersion ? qsTr("Installing version %1").arg(device.updateVersion) : qsTr("Changing the system"), says: device.updateDone + "%" },
            restart: { label: qsTr("Restart into version %1").arg(device.updateVersion), about: qsTr("If it does not work, this device goes back by itself."), run: () => device.restart() },
            failed: { label: qsTr("Try again"), about: device.updateSays, run: () => device.checkForUpdate() }
        }
        if (states[device.update]) lines.push(Object.assign({ sign: "update" }, states[device.update]))
        if (device.update === "none") return lines
        if (device.heldBack && device.update !== "installing")
            lines.push({ label: qsTr("Version %1 is held back").arg(device.heldBack), sign: "warning",
                about: device.added.length ? qsTr("It does not go together with %1.").arg(device.added.join(", ")) : qsTr("It does not go together with the changes to this system."),
                run: () => ask({ title: qsTr("Version %1 is held back").arg(device.heldBack), text: qsTr("Your files stay, whatever you choose."),
                    choices: [{ label: qsTr("Leave it as it is") },
                        ...(device.knowsWhich ? [{ label: device.added.length > 1 ? qsTr("Remove them and update") : qsTr("Remove it and update"), sign: "update", about: device.added.join(", "), run: () => device.updateWithout() }] : []),
                        { label: qsTr("Go back to the tested system"), about: qsTr("Takes away everything that was added."), sign: "restart", run: () => device.useTested() }] }) })
        const ways = { install: qsTr("Installed"), look: qsTr("Only looked for"), off: qsTr("Off") }
        lines.push({ label: qsTr("Automatic updates"), sign: "clock", says: ways[device.automatic] || "", run: () => ask({ title: qsTr("Automatic updates"), choices: [
            { label: qsTr("Install them"), kind: "choice", value: device.automatic === "install", about: qsTr("They start with the next restart. Not on a metered network, on a battery, or while something plays."), run: () => device.automatic = "install" },
            { label: qsTr("Only look for them"), kind: "choice", value: device.automatic === "look", about: qsTr("You decide here when to install one."), run: () => device.automatic = "look" },
            { label: qsTr("Neither"), kind: "choice", value: device.automatic === "off", about: qsTr("This device then gets no fixes unless you look for them."), run: () => device.automatic = "off" }] }) })
        return lines
    }

    Connections {
        target: network
        function onCouldNotJoin(name, why, wrongPassword) {
            // In the middle of typing something else, or in an app.
            if (!page.visible || page.typing || !windows.atHome) { page.tell(qsTr("%1 could not be joined").arg(name), why); return }
            if (wrongPassword) page.join(name, true)
            else page.ask({ title: qsTr("%1 could not be joined").arg(name), text: why, choices: [{ label: qsTr("All right") }] })
        }
    }
    // Networks come and go. While they are on the screen, look again now and then.
    Timer { interval: 15000; repeat: true; running: page.visible && page.section === "network"; onTriggered: network.look() }

    Words { x: Look.side; y: 76 * Look.u; text: qsTr("Settings"); font { pixelSize: 56 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
    Words { anchors { right: parent.right; rightMargin: Look.side } y: 90 * Look.u; text: device.time; font { pixelSize: 36 * Look.u; weight: Font.DemiBold } }
    Lines {
        id: left
        x: Look.side
        y: 196 * Look.u
        width: 480 * Look.u
        height: parent.height - y - 60 * Look.u
        list: page.sections
        onCurrentIndexChanged: if (activeFocus) { page.section = page.sections[currentIndex].name; page.region = ""; right.toFirst(); page.opened() }
        onBack: page.back()
        Keys.onRightPressed: right.enter()
        Keys.onReturnPressed: right.enter()
        Keys.onEnterPressed: right.enter()
        Keys.onSelectPressed: right.enter()
        // The section one is in stays marked while the remote is on the right.
        Rectangle {
            visible: !left.activeFocus && left.currentItem !== null
            parent: left.contentItem
            y: left.currentItem ? left.currentItem.y + 14 * Look.u : 0
            width: 5 * Look.u
            height: left.currentItem ? left.currentItem.height - 28 * Look.u : 0
            radius: width / 2
            color: Look.accent
        }
    }
    Lines {
        id: right
        focus: true
        anchors { left: left.right; leftMargin: 56 * Look.u; right: parent.right; rightMargin: Look.side; top: left.top; bottom: left.bottom }
        list: page.lines
        function enter() { if (list.some(stops)) { toFirst(); forceActiveFocus() } }
        onBack: {
            if (page.region === "?") { page.region = ""; toFirst() }
            else if (page.region) { page.region = "?"; toFirst() }
            else left.forceActiveFocus()
        }
        Keys.onLeftPressed: event => {
            const line = list[currentIndex]
            if (line && line.kind === "slider") event.accepted = false
            else back()
        }
    }
}
