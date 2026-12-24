import QtQuick

Window {
    id: window
    title: "Crumpet Home"
    // Not "full screen": KWin puts such a window over an open app while the quick menu, which
    // belongs to the same program, has the keys.
    visibility: Window.Maximized
    flags: Qt.Window | Qt.FramelessWindowHint
    color: Look.ground
    width: 1920
    height: 1080
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    // As high as the screen, or as high as its width allows, on an ultrawide or a square one.
    Binding { target: Look; property: "lines"; value: Math.min(window.height, window.width * 9 / 16) }

    // The light behind the page is of the colour of the app the remote is on.
    Item {
        anchors.fill: parent
        // In the settings it is the person's own colour.
        property color light: settings.shown ? Qt.darker(Look.deepAccent, 2.4) : home.light
        property bool second: false
        onLightChanged: settle.restart()
        // Not for every app that is only passed on the way.
        Timer {
            id: settle
            interval: 90
            onTriggered: {
                const next = parent.second ? one : two
                next.source = "image://glow/" + parent.light.toString().slice(-6)
                parent.second = !parent.second
            }
        }
        Image { id: one; anchors.fill: parent; visible: !Look.contrast; sourceSize.width: 640 }
        Image { id: two; anchors.fill: parent; visible: !Look.contrast; sourceSize.width: 640; opacity: parent.second ? 1 : 0; Behavior on opacity { NumberAnimation { duration: Look.slow } } }
        Component.onCompleted: settle.triggered()
    }
    HomePage {
        id: home
        anchors.fill: parent
        focus: true
        visible: opacity > 0
        opacity: settings.shown || starting.shown ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
        onWanted: what => {
            if (what === "power") window.power()
            else window.showSettings(what === "update" ? "system" : what === "settings" ? "" : what)
        }
        onOptions: (app, isWindow, group) => window.options(app, isWindow, group)
        onExplain: news => window.explain(news)
    }
    SettingsPage {
        id: settings
        property bool shown: false
        anchors.fill: parent
        visible: shown
        typing: keyboard.visible
        onTell: (title, text) => notes.say({ icon: "dialog-warning", title: title, text: text })
        onBack: window.showHome()
        onAsk: what => { sheet.from = settings; sheet.ask(what) }
        onType: what => { keyboard.from = settings; keyboard.ask(what) }
        onTakeBack: topic => {
            if (sheet.visible && sheet.topic === topic) sheet.hide()
            if (keyboard.visible && keyboard.topic === topic) keyboard.hide()
        }
    }
    // An app is on its way: said at once, since a big one takes seconds.
    Item {
        id: starting
        readonly property bool shown: !!apps.starting.id
        property var app: ({})
        property bool slow: false
        onShownChanged: slow = false
        Timer { interval: 8000; running: starting.shown; onTriggered: starting.slow = true }
        Connections { target: apps; function onStartingChanged() { if (apps.starting.id) starting.app = apps.starting } }
        anchors.fill: parent
        opacity: shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.smooth } }
        visible: opacity > 0
        // Nobody has to wait for it.
        Words {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 80 * Look.u }
            visible: starting.slow
            text: qsTr("Back") + ":  " + qsTr("Home screen")
            color: Look.dim
        }
        Column {
            anchors.centerIn: parent
            spacing: 36 * Look.u
            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 200 * Look.u; height: width
                sourceSize: Qt.size(Math.ceil(width), Math.ceil(width))
                source: starting.app.icon ? Look.icon(starting.app.icon) : ""
                scale: starting.shown ? 1 : 0.8
                Behavior on scale { NumberAnimation { duration: Look.slow; easing.type: Easing.OutBack } }
            }
            Words { anchors.horizontalCenter: parent.horizontalCenter; text: starting.app.name || ""; font { pixelSize: 44 * Look.u; weight: Font.DemiBold } }
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 220 * Look.u; height: 6 * Look.u; radius: height / 2; color: "#26ffffff"; clip: true
                Rectangle {
                    width: parent.width * 0.35; height: parent.height; radius: height / 2; color: Look.accent
                    NumberAnimation on x { running: starting.shown; from: -80 * Look.u; to: 220 * Look.u; duration: 1300; loops: Animation.Infinite; easing.type: Easing.InOutSine }
                }
            }
        }
    }
    Sheet { id: sheet }
    Keyboard { id: keyboard }

    // Nobody has touched it for ten minutes: a still picture can burn into a screen.
    Timer { id: idle; interval: 600000; running: windows.atHome; onTriggered: { clock.wander(); keys.resting = true } }
    Connections { target: keys; function onTouched() { idle.restart() } }
    Rectangle {
        anchors.fill: parent
        color: "black"
        visible: opacity > 0
        opacity: keys.resting ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.slow } }
        Column {
            id: clock
            function wander() { x = Look.side + Math.random() * (window.width - width - 2 * Look.side); y = Look.side + Math.random() * (window.height - height - 2 * Look.side) }
            opacity: 0.55
            Words { text: device.time; color: Look.accent; font { pixelSize: 120 * Look.u; weight: Font.Light } }
            Words { text: device.date; font.pixelSize: 32 * Look.u }
            Timer { interval: 30000; repeat: true; running: keys.resting; onTriggered: clock.wander() }
        }
    }

    QuickMenu {
        id: menu
        screen: window.screen
        keysElsewhere: pinPage.open
        onSettings: { windows.goHome(); window.closeAll(); window.showSettings("") }
    }
    PinPage { id: pinPage; screen: window.screen }
    Notes { id: notes; screen: window.screen; menuOpen: menu.open }

    // Leaving it with Back is not "All right": it is still there then.
    function explain(news) {
        sheet.from = home
        sheet.ask({ title: news.title, text: news.text, choices: [
            { label: qsTr("All right"), sign: "check", run: () => device.seenNews() },
            ...(news.kind === "held_back" && device.knowsWhich ? [{ label: device.added.length > 1 ? qsTr("Remove them and update") : qsTr("Remove it and update"), sign: "update",
                about: device.added.join(", "), run: () => { device.seenNews(); device.updateWithout(); window.showSettings("system") } }] : []),
            ...(news.kind === "held_back" ? [{ label: qsTr("Go back to the tested system"), sign: "restart",
                about: qsTr("Takes away everything that was added. Your files stay."), run: () => { device.seenNews(); device.useTested(); window.showSettings("system") } }] : []),
            ...(news.kind === "went_back" ? [{ label: qsTr("Try version %1 again").arg(news.version), sign: "update",
                about: qsTr("At the next restart. If it does not work, this device goes back by itself."), run: () => { device.seenNews(); device.tryAgain() } }] : [])] })
    }
    function showHome() { settings.shown = false; home.forceActiveFocus() }
    function showSettings(section) { settings.shown = true; settings.show(section) }
    function closeAll() { sheet.from = null; sheet.hide(); keyboard.from = null; if (keyboard.visible) keyboard.hide(); menu.hide() }
    function power() {
        sheet.from = home
        sheet.ask({ title: qsTr("Power"), choices: [
            { label: qsTr("Sleep"), sign: "sleep", run: () => device.sleep() },
            { label: qsTr("Restart"), sign: "restart", run: () => device.restart() },
            { label: qsTr("Turn off"), sign: "power", run: () => device.turnOff() }] })
    }
    function options(app, isWindow, group) {
        if (group === "start") {
            sheet.from = home
            sheet.ask({ title: app.name, text: app.about, choices: [
                { label: qsTr("Open"), sign: "open", run: () => home.begin(app) },
                { label: qsTr("Take this row away"), sign: "minus", about: qsTr("It can come back under Settings, Home screen."), run: () => device.suggests = false }] })
            return
        }
        const open = app.window || windows.windowOf(app.id)
        const choices = [{ label: open ? qsTr("Go to it") : qsTr("Open"), sign: "open", run: () => open ? windows.goTo(open) : apps.start(app.id) }]
        if (open) choices.push({ label: qsTr("Close it"), sign: "close", run: () => windows.close(open) })
        if (group === "home") {
            if (apps.home.length > 1) choices.push({ label: qsTr("Move it"), sign: "right", run: () => home.moving = app.id })
            choices.push({ label: qsTr("Take it off this row"), sign: "minus", about: qsTr("It stays installed, under More apps."), run: () => apps.removeFromHome(app.id) })
        } else if (!isWindow) {
            choices.push({ label: qsTr("Put it on the first row"), sign: "plus", run: () => apps.addToHome(app.id) })
        }
        if (app.flatpak) choices.push({ label: qsTr("See it in Crumpet Market"), sign: "market", about: qsTr("To update it or take it off this device."), run: () => {
            apps.showInMarket(app.id)
            const there = windows.windowOf("io.github.oncrumpet.market")
            if (there) windows.goTo(there)
        } })
        sheet.from = home
        sheet.ask({ title: app.name, text: app.about || "", icon: app.icon, choices: choices })
    }

    Connections {
        target: keys
        function onHome() {
            const wasHome = windows.atHome && !menu.open && !pinPage.open
            pinPage.leave()
            window.closeAll()
            window.showHome()
            apps.arrived()
            // From an app it leads home as one left it. At home it leads to the first app.
            if (wasHome) home.toStart()
            windows.goHome()
        }
        function onMenu() { if (pinPage.open) return; if (menu.open) menu.hide(); else menu.show() }
    }
    Connections {
        target: agent
        function onAsked(action, message, details, trouble) {
            const unit = details.unit || ""
            menu.hide()
            keys.resting = false
            pinPage.ask({
                title: unit === "crumpet-os-reset.service" ? qsTr("Erase this device?") : unit === "crumpet-os-rollback.service" ? qsTr("Go back to the version before?")
                    : unit.startsWith("crumpet-os-change@") ? qsTr("Change the system?") : message,
                text: qsTr("This needs the PIN that guards the system."),
                trouble: trouble, does: pin => agent.answer(pin), leaves: () => agent.cancel()
            })
        }
        function onEnded() { pinPage.over() }
        function onCouldNot(message) { notes.say({ icon: "dialog-warning", title: qsTr("That needs a password, which this device does not have"), text: message }) }
    }
    Connections { target: windows; function onCameHome() { idle.restart() } }
    Connections { target: apps; function onCouldNotStart(name, why) { notes.say({ icon: "dialog-warning", title: qsTr("%1 did not open").arg(name), text: why }) } }
    Connections {
        target: device
        function onCouldNot(what) { notes.say({ icon: "dialog-warning", title: qsTr("That did not work"), text: what }) }
        function onPictureChanged() {
            if (device.keepPicture > 0) {
                if (!sheet.visible || sheet.icon !== "video-display") {
                    sheet.from = settings.shown ? settings : home
                    sheet.ask({ title: qsTr("Can you see this?"), icon: "video-display", choices: [
                        { label: qsTr("Go back to what it was"), run: () => device.undoMode() }, { label: qsTr("Keep it"), run: () => device.keepMode() }] })
                }
                sheet.text = qsTr("Without an answer it goes back by itself: %1").arg(device.keepPicture)
            } else if (sheet.visible && sheet.icon === "video-display") sheet.hide()
        }
    }
}
