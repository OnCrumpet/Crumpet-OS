// The settings: a list of subjects, and a page for each.
import QtQuick
import "../ui"

Rectangle {
    id: page
    signal ask(var what)
    signal tell(string title, string text)
    signal practise
    property var pad                   // PinPad.qml
    readonly property var lockPin: pin // Inside PinTalk "pin" is its own.
    property var sheet                 // Ask.qml
    property bool shown: false
    property string section: ""
    property string region: ""         // of the time zones being chosen from: "here" for this country's, "?" for the regions
    property string choosing: ""       // a language, a country, or one of "allCountries"
    color: Look.ground
    visible: opacity > 0
    opacity: shown ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Look.quick } }

    readonly property var sections: [
        { name: "network", label: qsTr("Network"), sign: "wifi-3", about: network.kind === "none" ? qsTr("Not connected") : network.kind === "cable" ? qsTr("Connected by cable") : network.name },
        { name: "bluetooth", label: qsTr("Bluetooth"), sign: "headphones", about: !bluetooth.able ? qsTr("Nothing here has it") : bluetooth.on ? bluetooth.devices.filter(d => d.connected).map(d => d.name).join(", ") || qsTr("On") : qsTr("Off") },
        { name: "sound", label: qsTr("Sound"), sign: "sound", about: sound.works ? sound.volume + "%" : qsTr("Nothing here can play sound") },
        { name: "screen", label: qsTr("Screen"), sign: "sun", about: qsTr("Brightness, size of words") },
        ...(pin.can ? [{ name: "lock", label: qsTr("Lock screen"), sign: "lock", about: pin.on ? qsTr("Asks for a PIN") : qsTr("Opens with a swipe") }] : []),
        { name: "time", label: qsTr("Date and time"), sign: "clock", about: zoneName },
        { name: "place", label: qsTr("Language and country"), sign: "globe", about: [languageName, countryName].filter(n => n).join(" · ") },
        { name: "home", label: qsTr("Home screen"), sign: "home", about: qsTr("Make it yours, or go back to Plasma Mobile") },
        { name: "system", label: qsTr("Updates and system"), sign: "update", about: device.version }
    ]
    function show(name) { region = choosing = ""; section = name || ""; shown = true; opened() }
    function hide() { shown = false }
    function opened() { if (section === "network") network.look(); if (section === "system" && systemPin.can) systemPin.look(); if (section === "lock" && startCode.can) startCode.look(); list.positionViewAtBeginning() }
    function back() {
        if (choosing) choosing = choosing === "allCountries" ? "countries" : ""
        else if (region === "here") region = ""
        else if (region === "?") region = place.country ? "here" : ""
        else if (region) region = "?"
        else if (section) section = ""
        else hide()
        list.positionViewAtBeginning()
    }
    readonly property var lines: section === "network" ? networkLines() : section === "bluetooth" ? bluetoothLines() : section === "sound" ? soundLines() : section === "screen" ? screenLines()
        : section === "lock" ? lockLines() : section === "time" ? timeLines() : section === "place" ? placeLines() : section === "home" ? homeLines() : section === "system" ? systemLines()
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
    function bluetoothLines() {
        if (!bluetooth.able) return [{ kind: "says", sign: "headphones", label: qsTr("This phone has no Bluetooth that works.") }]
        const lines = [{ kind: "switch", label: qsTr("Bluetooth"), sign: "headphones", value: bluetooth.on, run: () => bluetooth.turn(!bluetooth.on) }]
        if (!bluetooth.on) return lines
        const part = (label, some) => {
            if (some.length) lines.push({ kind: "head", label: label })
            for (const d of some) lines.push({ kind: "choice", label: d.name, sign: d.sign, value: d.paired && d.connected,
                about: d.battery >= 0 ? qsTr("Battery %1%").arg(d.battery) : "",
                says: bluetooth.busy === d.id ? qsTr("Connecting") : d.paired && !d.connected ? qsTr("Not connected") : "",
                run: () => {
                    if (bluetooth.busy === d.id) ask({ title: d.name, choices: [{ label: qsTr("Stop connecting"), sign: "close", run: () => bluetooth.giveUp() }] })
                    else if (!d.paired) bluetooth.connectTo(d.id)
                    else ask({ title: d.name, choices: [
                        d.connected ? { label: qsTr("Disconnect"), sign: "close", run: () => bluetooth.disconnectFrom(d.id) } : { label: qsTr("Connect"), sign: d.sign, run: () => bluetooth.connectTo(d.id) },
                        { label: qsTr("Forget it"), sign: "delete", about: qsTr("It has to be paired again after that."), run: () => bluetooth.forget(d.id) }] })
                } })
        }
        part(qsTr("Yours"), bluetooth.devices.filter(d => d.paired))
        part(qsTr("Found nearby"), bluetooth.devices.filter(d => !d.paired && d.useful))
        part(qsTr("Phones, computers and others"), bluetooth.devices.filter(d => !d.paired && !d.useful))
        lines.push({ kind: "says", sign: "nearby", label: qsTr("Looking for more"), about: qsTr("Set the headphones or the watch to pair. It is often a button that is held until a light blinks.") })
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
        if (turning.able) lines.push({ kind: "switch", label: qsTr("Turn with the phone"), sign: "turning", value: !turning.locked, run: () => turning.locked = !turning.locked,
            about: turning.locked ? qsTr("The screen stays as it is. To keep it on its side, switch this on, turn the phone, and switch it off again.") : qsTr("Hold the phone on its side, and the screen and the apps turn along.") })
        lines.push({ kind: "head", label: qsTr("Size of words and pictures, on the home screen") })
        for (const [size, label] of [[0.9, qsTr("Smaller")], [1, qsTr("Usual")], [1.1, qsTr("Larger")], [1.2, qsTr("Very large")]])
            lines.push({ kind: "choice", label: label, value: Math.abs(device.size - size) < 0.04, run: () => device.size = size })
        lines.push({ kind: "head", label: "" }, { kind: "switch", label: qsTr("Less movement"), about: qsTr("Things change at once instead of sliding."), value: device.calm, run: () => device.calm = !device.calm })
        return lines
    }
    function lockLines() {
        const lines = [{ kind: "switch", label: qsTr("Ask for a PIN"), sign: "lock", value: pin.on, about: pin.on ? "" : qsTr("Without one, whoever has this phone can open it with a swipe."),
            run: () => pin.on ? lockTalk.takeAway() : lockTalk.set() }]
        if (pin.on) lines.push({ kind: "go", label: qsTr("Change the PIN"), sign: "keys", run: () => lockTalk.change() })
        if (!startCode.can) return lines
        lines.push({ kind: "head", label: qsTr("If the phone is stolen") })
        // Only now: nobody can show it a second time.
        if (startCode.recovery) lines.push(
            { kind: "says", sign: "keys", label: "\u200e" + startCode.recovery.replace(/(.{5})(?=.)/g, "$1 "), about: qsTr("Write this recovery key down now. It opens your files if you forget the start code, and is shown only once. Keep it on paper, and not with the phone.") },
            { kind: "go", label: qsTr("I have written it down"), sign: "check", run: () => startCode.forgetRecovery() })
        lines.push({ kind: "switch", label: qsTr("Protect files with a start code"), sign: "lock", value: startCode.on,
            about: startCode.busy ? qsTr("One moment. This can take a minute.") : startCode.left ? qsTr("The code counts, but an old key could not be destroyed. Restart the phone and choose a code once more.") : startCode.on ? qsTr("You are asked for it after each restart. Until then the phone cannot ring or sound an alarm.") : qsTr("Without one, a thief with a computer can read the files on this phone, whatever the PIN is."),
            run: () => startCode.busy ? undefined : startCode.on ? codeTalk.takeAway() : startCode.pins.length ? codeTalk.change() : codeTalk.set() })
        if (startCode.on) lines.push({ kind: "go", label: qsTr("New start code and recovery key"), sign: "keys", run: () => startCode.busy ? undefined : codeTalk.change() })
        return lines
    }
    /// Somebody is typing a PIN for these pages.
    readonly property bool typing: lockTalk.busy || systemTalk.busy || codeTalk.busy
    readonly property alias systemTalk: systemTalk
    PinTalk {
        id: lockTalk
        pin: page.lockPin; page: page.pad
        about: qsTr("At least 4 digits. If you forget it, only erasing the phone helps.")
        onFailed: why => page.tell(qsTr("That did not work"), why)
    }
    PinTalk {
        id: codeTalk
        pin: startCode; page: page.pad; least: 10
        choose: qsTr("Choose a start code")
        about: qsTr("At least 10 digits. You need it only after a restart. If you lose it and the recovery key, nobody can open your files again.")
        twice: qsTr("The same start code again")
        now: startCode.on ? qsTr("The start code as it is now, or the recovery key") : startCode.pins[0] === "system" ? qsTr("The PIN of the system as it is now") : qsTr("Your PIN as it is now")
        also: !startCode.on && startCode.pins.length > 1 ? qsTr("The PIN of the lock screen") : ""
        off: qsTr("The start code, to turn it off")
        // The recovery key is on that page, and somewhere else nobody would see it.
        onKept: if (startCode.recovery) page.show("lock")
        onFailed: why => { if (startCode.recovery) page.show("lock"); page.tell(qsTr("That did not work"), why) }
    }
    PinTalk {
        id: systemTalk
        pin: systemPin; page: page.pad
        choose: qsTr("Choose a PIN for the system")
        about: qsTr("At least 4 digits, and not those of the lock screen. If you forget it, the phone may have to be erased.")
        now: qsTr("The PIN of the system as it is now")
        off: qsTr("The PIN of the system, to turn it off")
        onKept: device.readSystem()
        onFailed: why => page.tell(qsTr("That did not work"), why)
    }
    function timeLines() {
        if (region === "here") return [
            ...place.zones().map(z => ({ kind: "choice", label: z.name, about: (z.others || []).join(", "), says: z.time, value: z.id === device.zone, run: () => { place.setZone(z.id); region = "" } })),
            { kind: "go", label: qsTr("Somewhere else"), run: () => { region = "?"; list.positionViewAtBeginning() } }]
        if (region === "?") return device.regions().map(r => ({ kind: "go", label: regionName(r), run: () => { region = r; list.positionViewAtBeginning() } }))
        if (region) return device.zonesIn(region).map(z => ({ kind: "choice", label: z.name, says: z.time, value: z.id === device.zone, run: () => { device.setZone(z.id); region = ""; list.positionViewAtBeginning() } }))
        return [
            { kind: "says", label: device.time, about: device.date, sign: "clock" },
            { kind: "go", label: qsTr("Time zone"), says: zoneName, run: () => { region = place.country ? "here" : "?"; list.positionViewAtBeginning() } },
            { kind: "switch", label: qsTr("12-hour clock"), value: device.halfDays, run: () => device.halfDays = !device.halfDays }]
    }
    readonly property string zoneName: device.zone.split("/").pop().replace(/_/g, " ")
    function regionName(region) {
        return ({ America: qsTr("America"), Europe: qsTr("Europe"), Asia: qsTr("Asia"), Africa: qsTr("Africa"), Australia: qsTr("Australia"), Pacific: qsTr("Pacific"),
            Atlantic: qsTr("Atlantic"), Indian: qsTr("Indian Ocean"), Antarctica: qsTr("Antarctica") })[region] || region
    }
    readonly property string languageName: (place.languages.find(l => l.id === place.language) || { name: "" }).name
    readonly property string countryName: {
        const named = list => (list.find(c => c.id === place.country) || {}).name
        return !place.language || !place.country ? "" : named(place.countries(false)) || named(place.countries(true)) || place.country
    }
    function placeLines() {
        const to = what => { choosing = what; list.positionViewAtBeginning() }
        if (choosing === "languages") return place.languages.map(l => ({ kind: "choice", label: l.name, value: l.id === place.language, run: () => { place.changeLanguage(l.id); to("") } }))
        if (choosing) {
            const all = choosing === "allCountries"
            const lines = place.countries(all).map(c => ({ kind: "choice", label: c.name, value: c.id === place.country, run: () => {
                place.setCountry(c.id)
                const zones = place.zones()
                to("")
                // One zone was set already. Of several, only the person knows theirs.
                if (zones.length > 1 && !zones.some(z => z.id === device.zone)) { section = "time"; region = "here" }
            } }))
            return all ? lines : [...lines, { kind: "go", label: qsTr("Another country"), run: () => to("allCountries") }]
        }
        return [
            { kind: "go", label: qsTr("Language"), sign: "globe", says: languageName, run: () => to("languages") },
            { kind: "go", label: qsTr("Country"), sign: "home", about: qsTr("This decides how dates, times and prices look."), says: countryName, run: () => to("countries") },
            { kind: "says", sign: "info", label: qsTr("Apps that are open follow when they are opened again.") }]
    }
    function homeLines() {
        return [
            { kind: "go", label: qsTr("Go back to Plasma Mobile"), about: qsTr("KDE's interface for phones. You can return from there."), sign: "restart",
              run: () => ask({ title: qsTr("Go back to Plasma Mobile?"), text: qsTr("Open apps are closed. To return, open “Crumpet's own home screen” there."), choices: [
                  { label: qsTr("Go back"), sign: "restart", run: () => power.usePlasma() }, { label: qsTr("Stay here"), sign: "home" }] }) },
            { kind: "go", label: qsTr("Practise the swipes"), about: qsTr("How to go home, change the app and see what is new."), sign: "phone", run: () => practise() },
            { kind: "head", label: qsTr("Make it yours") },
            { kind: "says", label: qsTr("Every page is a plain file"), about: qsTr("Copy one from /usr/share/crumpet-home/phone to ~/.local/share/crumpet-home/phone and change it. If it does not work, the original is used.") }]
    }
    function systemLines() {
        const lines = [{ kind: "says", label: device.version, sign: "info" }]
        const states = {
            idle: { label: qsTr("Look for an update"), about: device.updateSays || device.looked, run: () => device.checkForUpdate() },
            busy: { kind: "says", label: qsTr("The system is being changed"), about: qsTr("This can be an update that comes by itself. Nothing restarts without you.") },
            checking: { kind: "says", label: qsTr("Looking for an update") },
            available: { label: qsTr("Install version %1").arg(device.updateVersion), about: qsTr("You can go on using the phone. It starts with the next restart."), run: () => device.installUpdate() },
            installing: { kind: "says", label: device.updateVersion ? qsTr("Installing version %1").arg(device.updateVersion) : qsTr("Changing the system"), says: device.updateDone + "%" },
            restart: { label: qsTr("Restart into version %1").arg(device.updateVersion), about: qsTr("If it does not work, this phone goes back by itself."), run: () => device.restart() },
            failed: { label: qsTr("Try again"), about: device.updateSays, run: () => device.checkForUpdate() }
        }
        if (states[device.update]) lines.push(Object.assign({ sign: "update" }, states[device.update]))
        if (device.update === "none") return lines
        const added = [...device.added] // A copy, or the button would take what the system says by then.
        if (device.heldBack && device.update !== "installing")
            lines.push({ label: qsTr("Version %1 is held back").arg(device.heldBack), sign: "warning",
                about: device.added.length ? qsTr("It does not go together with %1.").arg(device.added.join(", ")) : qsTr("It does not go together with the changes to this system."),
                run: () => ask({ title: qsTr("Version %1 is held back").arg(device.heldBack), text: qsTr("Your files stay, whatever you choose."),
                    choices: [{ label: qsTr("Leave it as it is") },
                        ...(device.knowsWhich ? [{ label: added.length > 1 ? qsTr("Remove them and update") : qsTr("Remove it and update"), sign: "update", about: added.join(", "), run: () => device.updateWithout(added) }] : []),
                        { label: qsTr("Go back to the tested system"), about: qsTr("Takes away everything that was added."), sign: "restart", run: () => device.useTested() }] }) })
        const ways = { install: qsTr("Installed"), look: qsTr("Only looked for"), off: qsTr("Off") }
        lines.push({ label: qsTr("Automatic updates"), sign: "clock", says: ways[device.automatic] || "", run: () => ask({ title: qsTr("Automatic updates"), choices: [
            { label: qsTr("Install them"), kind: "choice", value: device.automatic === "install", about: qsTr("They start with the next restart. Not on a metered network, on a battery, or while something plays."), run: () => device.automatic = "install" },
            { label: qsTr("Only look for them"), kind: "choice", value: device.automatic === "look", about: qsTr("You decide here when to install one."), run: () => device.automatic = "look" },
            { label: qsTr("Neither"), kind: "choice", value: device.automatic === "off", about: qsTr("This device then gets no fixes unless you look for them."), run: () => device.automatic = "off" }] }) })
        if (systemPin.can) lines.push({ kind: "switch", label: qsTr("Ask for a PIN before the system is changed"), sign: "lock", value: systemPin.on,
            about: systemPin.on ? qsTr("Also before everything is erased. This is not the PIN of the lock screen.") : qsTr("Without one, whoever has this phone open can change or erase the system, and so can a program."),
            run: () => systemPin.on ? systemTalk.takeAway() : systemTalk.set() })
        if (systemPin.can && systemPin.on) lines.push({ kind: "go", label: qsTr("Change the PIN of the system"), sign: "keys", run: () => systemTalk.change() })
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
    readonly property bool searching: shown && section === "bluetooth" && windows.atHome
    onSearchingChanged: { bluetooth.look(searching); if (!searching && sheet.takeBack("bluetooth")) bluetooth.giveUp() }
    Connections {
        target: bluetooth
        function onAsks(kind, name, code) {
            sheet.takeBack("bluetooth")
            // Only what was chosen here can pair, and only while someone is looking.
            if (kind && !page.searching) bluetooth.answer("")
            else if (kind === "same") page.ask({ topic: "bluetooth", title: qsTr("Does %1 show %2?").arg(name).arg(code), no: () => bluetooth.giveUp(), choices: [
                { label: qsTr("Yes, connect"), sign: "check", run: () => bluetooth.answer("yes") }, { label: qsTr("No"), sign: "close", run: () => bluetooth.giveUp() }] })
            else if (kind === "type") page.ask({ topic: "bluetooth", title: code, text: qsTr("Type this on %1, then press Enter there. It waits half a minute.").arg(name), no: () => bluetooth.giveUp(), choices: [
                { label: qsTr("Stop connecting"), sign: "close", run: () => bluetooth.giveUp() }] })
            else if (kind === "code") page.ask({ topic: "bluetooth", title: qsTr("The code of %1").arg(name), text: qsTr("It is on its screen or in its manual, often 0000."), no: () => bluetooth.giveUp(),
                field: { least: 1, digits: true, label: qsTr("Done"), does: code => bluetooth.answer(code) } })
        }
        function onCouldNotConnect(name, why) {
            if (page.searching) page.ask({ title: qsTr("%1 could not be connected").arg(name), text: why, choices: [{ label: qsTr("All right") }] })
            else page.tell(qsTr("%1 could not be connected").arg(name), why)
        }
    }
    // Networks come and go. While they are on the screen, look again now and then.
    Timer { interval: 15000; repeat: true; running: page.shown && page.section === "network" && windows.atHome; onTriggered: network.look() }

    MouseArea { anchors.fill: parent }
    Item {
        id: head
        width: parent.width; height: 76 * Look.u
        Rectangle {
            anchors { left: parent.left; leftMargin: 12 * Look.u; verticalCenter: parent.verticalCenter }
            width: 44 * Look.u; height: width; radius: width / 2; color: back.pressed ? "#24ffffff" : "transparent"
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Back")
            Sign { anchors.centerIn: parent; name: place.rightToLeft ? "right" : "left"; size: 24 * Look.u }
            TapHandler { id: back; onTapped: page.back() }
        }
        Words {
            anchors { left: parent.left; leftMargin: 64 * Look.u; right: parent.right; rightMargin: 20 * Look.u; verticalCenter: parent.verticalCenter }
            text: page.region ? ["?", "here"].includes(page.region) ? qsTr("Time zone") : page.regionName(page.region) : page.choosing ? page.choosing === "languages" ? qsTr("Language") : qsTr("Country") : page.section ? page.sections.find(s => s.name === page.section).label : qsTr("Settings")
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
