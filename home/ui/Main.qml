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
    // Alt+F4 on a keyboard would leave a black screen.
    onClosing: close => close.accepted = false
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    // As high as the screen, or as high as its width allows, on an ultrawide or a square one.
    Binding { target: Look; property: "lines"; value: Math.min(window.height, window.width * 9 / 16) }

    HandOver { id: handOver; busy: window.asking || whoPage.choosing; onTrouble: why => window.say(why) }
    // Whose home screen it is: "grown", "child", "over" when a child's time is, or "who" when
    // nobody has said yet who is there.
    readonly property string stage: handOver.waits ? "who" : family.who === "grown" ? "grown" : !family.child ? "who" : family.child.left === 0 ? "over" : "child"
    readonly property Item front: stage === "who" ? whoPage : stage === "over" ? timeUp : stage === "child" ? childHome : home
    readonly property bool shut: stage === "who" || stage === "over"
    onStageChanged: {
        settling.restart()
        closeAll()
        if (asking) pinPage.leave()
        settings.shown = false
        // Asked at once, or an app would be heard or seen a little longer. Not by `shut`, which still says
        // what was true of the stage before.
        if (stage === "who" || stage === "over") { apps.arrived(); corner.end(); sound.pauseAll() }
        if (stage === "grown" || stage === "child") corner.back()
        windows.goHome()
        // Later, since a page that is not shown yet cannot have the remote.
        Qt.callLater(arrive)
        if (stage === "grown") { Qt.callLater(handBack); Qt.callLater(tellWishes) }
    }
    function arrive() { showHome(); front.toStart() }
    property string lastWho: ""
    property string whoBefore: ""      // and who had it before that
    Connections { target: family; function onChanged() { if (family.who && family.who !== window.lastWho) { window.whoBefore = window.lastWho; window.lastWho = family.who } } }
    Component.onCompleted: lastWho = family.who
    // Whoever only did something for a child may walk away from it, and leaves them all of this.
    function handBack() {
        const child = family.children.find(c => c.id === whoBefore)
        whoBefore = "" // Later it is this grown-up who had it.
        if (stage === "grown" && child) notes.say({ topic: "hand", icon: "dialog-information", title: qsTr("%1 had the TV before you").arg(child.name), text: qsTr("Before you give the remote back, press the two heads at the top. Settings and every app are open here.") })
    }
    // Or a grown-up would think it settled, and the child asks for the PIN again tomorrow.
    property string notKept: ""
    Connections {
        target: family
        function onChanged() {
            const { lent, kept } = family.rules
            if (!kept || kept === true || !lent || lent === notKept) return
            notKept = lent
            notes.say({ topic: "own", icon: "dialog-warning", title: qsTr("This phone is allowed only this time"), text: kept === "late" ? qsTr("It came more than ten minutes after the PIN. To keep it as their own, choose it again with the PIN and stay until the film runs.") : qsTr("This TV cannot tell which one it is, or its storage is full. So it needs the PIN again next time.") })
        }
    }
    // Once for each wish, when a grown-up is there.
    property var wishesTold: []
    function tellWishes() {
        const all = family.children, key = c => Child.wished(c).map(app => c.id + " " + app.id)
        const names = all.filter(c => key(c).some(one => !wishesTold.includes(one))).map(c => c.name)
        wishesTold = [].concat(...all.map(key))
        if (names.length) notes.say({ icon: "dialog-information", title: qsTr("Wishes from %1").arg(Qt.locale().createSeparatedList(names)), text: qsTr("They are in Settings, under Children.") })
    }
    // What the grown-ups left open is closed for a child, which needs no telling.
    Timer { id: settling; interval: 6000 }
    property bool taking: false // an app is being taken away, and its window closed before the answer is here

    // The light behind the page is of the colour of the app the remote is on.
    Item {
        anchors.fill: parent
        // In the settings it is the person's own colour, and everywhere once they have chosen another than ours.
        property color light: window.stage !== "grown" ? Look.surface : settings.shown ? Qt.darker(Look.deepAccent, 2.4) : device.colour !== "orange" ? Qt.darker(Look.deepAccent, 2) : home.light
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
    // Or a picture of one's own. Not for a child, whose screen it is not, and not behind the settings, where there is much to read.
    Image {
        anchors.fill: parent
        source: device.behind && !Look.contrast ? "image://behind/" + device.behind : ""
        sourceSize: Qt.size(Math.round(window.width * Screen.devicePixelRatio), Math.round(window.height * Screen.devicePixelRatio))
        asynchronous: true
        cache: false
        visible: opacity > 0
        opacity: status === Image.Ready && window.stage === "grown" && !settings.shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
    }
    HomePage {
        id: home
        anchors.fill: parent
        focus: true
        messages: mail.unseen
        // Not only out of sight: while it is a child's, no key gets here either.
        enabled: window.stage === "grown"
        // At once, or for a moment the settings would stand on top of it.
        visible: opacity > 0 && !settings.visible
        opacity: settings.shown || starting.shown || window.stage !== "grown" ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
        onWanted: what => {
            if (what === "power") window.power()
            else if (what === "who") window.other()
            else if (what === "ask") ask.begin()
            else if (what === "playing") { const its = windows.windowOf(playing.now.id || ""); if (its) windows.goTo(its); else menu.show() }
            else window.showSettings(what === "update" ? "system" : what === "settings" ? "" : what)
        }
        onOptions: (app, isWindow, group) => window.options(app, isWindow, group)
        onExplain: news => window.explain(news)
        // Once is enough to know it.
        property bool toldOfReturn: false
        onCameBack: name => {
            if (!toldOfReturn) notes.say({ topic: "return", icon: "dialog-information", title: qsTr("%1 is as you left it").arg(name), text: qsTr("For its first page, hold OK on it on the home screen.") })
            toldOfReturn = true
        }
    }
    ChildHome {
        id: childHome
        anchors.fill: parent
        enabled: window.stage === "child"
        visible: opacity > 0
        opacity: window.stage === "child" && !starting.shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
        onOther: window.other()
        onPower: window.power()
        onMore: app => window.options(app, false, "child")
        onWantsPhone: Child.film(family.child, family.rules, window.grownUp)
        onWantsSound: menu.show()
        onMine: faces => Child.me(family.child, { ask: what => { sheet.from = childHome; sheet.ask(what) }, other: window.other, faces: faces ? () => childHome.open("faces") : null })
        onWished: app => {
            sheet.from = childHome
            sheet.ask({ signs: ["heart", "go", "grownup"], title: qsTr("You wish for %1").arg(app.name), text: qsTr("A grown-up sees it the next time they use this TV. Is one with you now?"), choices: [
                { label: qsTr("Go on wishing"), sign: "heart" }, { label: qsTr("A grown-up is here"), sign: "grownup", run: () => childHome.wantsApp() }] })
        }
        onTrouble: why => notes.say({ topic: "child", icon: "dialog-warning", title: qsTr("That did not work"), text: why })
        onWantsApp: window.withPin(qsTr("Another app for %1?").arg(child.name), qsTr("A grown-up enters the PIN and chooses one."), () => { childHome.leave(); Child.offer(window.grownUp) })
    }
    TimeUp {
        id: timeUp
        anchors.fill: parent
        visible: window.stage === "over"
        onOther: window.other()
        onPower: window.power()
        onMore: window.withPin(qsTr("More time for %1?").arg(child.name), qsTr("A grown-up enters the PIN and says how much."), () => window.giveTime())
    }
    WhoPage {
        id: whoPage
        before: window.lastWho
        anchors.fill: parent
        visible: window.stage === "who"
        onGrown: window.withPin(qsTr("Grown-ups only"), qsTr("Enter the PIN of this device."), () => whoPage.choose("grown"))
        onChosen: handOver.end()
        onPower: window.power()
        onTrouble: why => window.say(why)
    }
    SettingsPage {
        id: settings
        property bool shown: false
        anchors.fill: parent
        visible: shown && window.stage === "grown"
        opacity: starting.shown ? 0 : 1
        typing: keyboard.visible
        inbox: mail
        seen: windows.atHome && !window.tvOff && !keys.resting
        onWantsApp: id => window.goToApp(id)
        onTell: (title, text) => notes.say({ icon: "dialog-warning", title: title, text: text })
        // To the app from which one came here, if it is still open.
        onBack: { const from = window.cameFrom; window.showHome(); if (windows.open.some(app => app.window === from)) windows.goTo(from) }
        onWantsPin: then => pinTalk.first(then)
        onChangesPin: pinTalk.change()
        onEndsPin: pinTalk.takeAway()
        onGivesAway: handOver.begin()
        onWantsHelp: window.goToApp("io.github.oncrumpet.help")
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
        // The home screens end the waiting themselves. The settings, from which some apps open, do not.
        onShownChanged: {
            slow = false
            if (settings.visible && !sheet.focus && !keyboard.visible) (shown ? starting : settings).forceActiveFocus()
        }
        Keys.onPressed: event => {
            if (stops.isBack(event.key) && !event.isAutoRepeat) { apps.callOff(); if (!windows.atHome) windows.goHome() }
            event.accepted = true
        }
        Press { id: stops }
        property var app: ({})
        property bool slow: false
        Timer { interval: 8000; running: starting.shown; onTriggered: starting.slow = true }
        Connections { target: apps; function onStartingChanged() { if (apps.starting.id) starting.app = apps.starting } }
        anchors.fill: parent
        opacity: shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.smooth } }
        visible: opacity > 0
        // Nobody has to wait for it.
        Column {
            id: patience
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 80 * Look.u }
            spacing: 14 * Look.u
            visible: starting.slow
            // After its first window has gone it may as well be ending.
            Words { visible: !starting.app.again; anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Still starting. The first time can take a few minutes.") }
            Words { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Back") + ":  " + (settings.visible ? qsTr("Settings") : qsTr("Home screen")); color: Look.dim }
        }
        Column {
            anchors { centerIn: parent; verticalCenterOffset: starting.slow ? Math.min(0, starting.height / 2 - 120 * Look.u - patience.height - height / 2) : 0 }
            spacing: 36 * Look.u
            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 200 * Look.u; height: width
                sourceSize: Qt.size(Math.ceil(width), Math.ceil(width))
                source: starting.app.icon && !drawn.name ? Look.icon(starting.app.icon) : ""
                Sign { id: drawn; anchors.fill: parent; size: parent.width; name: window.stage === "child" ? Games.drawn(starting.app).sign || "" : starting.app.sign || ""; visible: name !== "" }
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
    Keyboard { id: keyboard; knows: place; spared: corner.now.window && windows.atHome ? 0.17 * height : 0 }
    ListenPage { id: listening; covered: window.wayCovered || window.shut || window.tvOff || !windows.atHome }
    FindSomething {
        id: ask
        // The titles of the settings, in the language of the screen.
        places: [{ id: "", name: qsTr("Settings") }, ...settings.sections.map(section => ({ id: section.name, name: section.label }))]
        onType: what => { keyboard.from = home; keyboard.ask(what) }
        onSpeak: what => { listening.from = home; listening.ask(what) }
        onChoose: what => { sheet.from = home; sheet.ask(what) }
        onPlaceWanted: name => window.showSettings(name)
        onTell: title => notes.say({ icon: "dialog-information", title: title })
    }

    // Nobody has touched it for ten minutes: a still picture can burn into a screen.
    Timer { id: idle; interval: 600000; running: windows.atHome; onTriggered: { clock.wander(); keys.resting = true } }
    // Not behind an app: restart() would start it there too, and a film would end on the black page.
    function someoneIsHere() { if (windows.atHome) idle.restart() }
    // An alarm lights a dark screen, but it is no proof that somebody is there.
    property bool lit: false
    Connections {
        target: keys
        function onTouched() { window.someoneIsHere(); window.lit = false }
        function onRestingChanged() { if (!keys.resting) window.someoneIsHere(); else window.lit = false }
    }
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

    // Music is for the home screen alone. An app that is on its way already ends it, so that it is
    // gone before a film begins. Apps that play without saying so are noticed by the program itself.
    property bool tvOff: false
    Binding {
        target: music
        property: "fits"
        value: windows.atHome && !starting.shown && !playing.any && !keys.resting && !window.lit && !window.tvOff && sound.works && !sound.muted && !listening.visible
    }
    // Which of its layers play. Each of these has a feeling of its own (music/README.md). While
    // someone types, and after five minutes alone, only the ambience stays.
    // Moving, pressing and the quick menu change nothing: it stays in the background.
    Binding {
        target: music
        property: "scene"
        value: keyboard.visible || pinPage.open ? "typing" : alone.minutes >= 5 ? "left" : alone.minutes >= 1 || window.shut ? "alone" : window.stage === "child" ? "child" : settings.shown ? "settings" : "home"
    }
    Timer {
        id: alone
        property int minutes: 0
        interval: 60000
        repeat: true
        running: windows.atHome
        onTriggered: ++minutes
        function someone() { minutes = 0; if (windows.atHome) restart() }
    }
    Connections { target: keys; function onTouched() { alone.someone() } }
    // Soft bells, for whoever stays to watch the system being changed, and a chime when it is done.
    readonly property int watched: settings.watching && device.update === "installing" ? device.updateDone : -1
    onWatchedChanged: if (watched < 0 && settings.watching) music.installed(device.update !== "failed"); else music.percent = watched
    Connections { target: tv; function onTurnedOff() { window.tvOff = true } }
    Connections {
        target: listen
        function onCame() { notes.say({ calm: mail.film, icon: "dialog-information", title: qsTr("The TV can listen now"), text: qsTr("Choose “Find something” and say it.") }) }
        function onFailed(why) {
            const says = { full: [qsTr("The download did not work"), qsTr("There is not enough room on this device.")],
                           lost: [qsTr("The download did not work"), qsTr("Try again in Settings, under Privacy.")],
                           weak: [qsTr("This TV was too slow to understand speech"), qsTr("Choose “Find something” to try it again.")],
                           unable: [qsTr("This TV cannot understand speech"), qsTr("What it needs for that does not run here. You can still type.")] }[why]
            if (says) notes.say({ calm: mail.film, icon: "dialog-information", title: says[0], text: says[1] })
        }
    }
    Connections { target: keys; function onTouched() { window.tvOff = false } }

    QuickMenu {
        id: menu
        screen: window.screen
        keysElsewhere: pinPage.open || ringing.open || magnified.moving
        onLookAround: magnified.begin()
        messages: mail.list.length
        onWantsMessages: window.settingsFrom(windows.front, "messages")
        onEndsAt: minutes => {
            const when = new Date(Date.now() + minutes * 60000)
            notes.say({ topic: "bedtime", icon: "clock", title: minutes ? qsTr("The TV turns off at %1").arg(bells.written(when.getHours() * 60 + when.getMinutes())) : qsTr("The sleep timer is off") })
        }
        onOther: { windows.goHome(); window.other() }
        onWantsHelp: window.goToApp("io.github.oncrumpet.help")
        onSettings: window.settingsFrom(windows.front, "")
    }
    Magnified {
        id: magnified
        screen: window.screen
        from: window.spoken
        covered: pinPage.open || ringing.open || menu.open
    }
    Connections { target: night; function onCouldNot() { notes.say({ icon: "dialog-warning", title: qsTr("Loud sounds stay as they are"), text: qsTr("The part that makes them softer did not start. Try it once more.") }) } }
    Connections {
        target: device
        // At least it gets dark, and nothing plays.
        function onStaysOn() { windows.goHome(); darkens.restart(); notes.say({ icon: "dialog-warning", title: qsTr("This device could not turn itself off") }) }
    }
    // Once what lay over it is gone: the pointer comes to another window then, which counts as a touch.
    Timer { id: darkens; interval: 1500; onTriggered: if (windows.atHome) keys.resting = true }
    // The small second picture, which the quick menu makes and steers.
    Connections {
        target: corner
        function onRoom(name) { notes.say({ topic: "corner", icon: "dialog-information", title: qsTr("%1 is small now").arg(name), text: qsTr("Open what you want to see large. Hold Home for the small picture.") }) }
        function onRefused(name) { notes.say({ topic: "corner", icon: "dialog-warning", title: qsTr("%1 cannot be a small picture").arg(name), text: qsTr("It only works as large as it is. It goes on as before.") }) }
        function onSlow(name) { notes.say({ topic: "corner-waits", icon: "clock", title: qsTr("%1 is getting small").arg(name), text: qsTr("It needs a moment.") }) }
        function onWaited() { notes.drop("corner-waits") }
        function onLate(name) { notes.say({ topic: "corner", icon: "dialog-warning", title: qsTr("%1 did not get small in time").arg(name), text: qsTr("It may have been busy. Try it once more.") }) }
        function onWouldEnd(name, small) {
            sheet.from = settings.shown ? settings : home
            sheet.ask({ title: qsTr("Open %1 instead of the small picture?").arg(name), text: qsTr("%1 shows one page at a time. The one in the corner would close.").arg(small), choices: [
                { label: qsTr("Open %1").arg(name), sign: "open", run: () => corner.goAhead() },
                { label: qsTr("Keep the small picture"), sign: "corner" }] })
        }
    }
    readonly property rect smallAt: {
        const nowhere = Qt.rect(0, 0, 0, 0)
        if (!windows.atHome || stage !== "grown" || starting.shown) return nowhere
        if (sheet.shown) return smallBeside()
        if (keyboard.visible) return smallAbove(0.125)
        return settings.shown ? smallAbove(150 * Look.u / height) : home.cornerPlace
    }
    /// A question or a menu is in the middle. With large words it is wider, and there is less room beside it.
    function smallBeside() {
        const edge = 0.0225, part = Math.min(0.26, (1 - sheet.wide / width) / 2 - 2 * edge), its = home.cornerPlace
        if (!settings.shown && its.width > 0 && its.width <= part) return its
        return Qt.rect(place.rightToLeft ? edge : 1 - edge - part, 0.96 - part, part, part)
    }
    /// The settings and the keyboard need all of the screen but its upper edge, beside the clock.
    function smallAbove(part) {
        const end = (Look.side + 230 * Look.u) / width
        return Qt.rect(place.rightToLeft ? end : 1 - end - part, 0.028, part, part)
    }
    Binding { target: corner; property: "atHome"; value: window.smallAt }
    /// The app that hears the keys: none with anything of ours over it, or a PIN to enter.
    readonly property string hears: {
        const free = !windows.atHome && !menu.open && !pinPage.open && !ringing.open && !window.shut
        const app = free ? windows.open.find(one => one.window === windows.front) : null
        return app ? app.id : ""
    }
    // For apps that only know a mouse.
    Binding { target: pointer; property: "app"; value: window.hears }
    Binding { target: keys; property: "backLeaves"; value: Games.deaf(window.hears) }
    // The app gets it as Escape. Pressed again it leads home, or Back would do nothing at all in many.
    Binding { target: keys; property: "backAsks"; value: pointer.backUnknown }
    Timer { id: backAgain; interval: 6000; onTriggered: notes.drop("back") }
    function onlyOnce() { backAgain.stop(); notes.drop("back") }
    onHearsChanged: onlyOnce() // The quick menu came over it, for example.
    function backOnce() {
        if (backAgain.running) { onlyOnce(); keys.askHome(); return }
        backAgain.restart()
        pointer.escape()
        notes.drop("pointer") // It would wait behind that, and be too late.
        notes.say({ topic: "back", icon: "go-home", title: qsTr("Back again leads to the home screen") })
    }
    Binding { target: pointer; property: "window"; value: windows.front }
    property var pointed: []           // the open apps that began with it already
    Connections { target: windows; function onChanged() { window.pointed = window.pointed.filter(id => windows.open.some(one => one.id === id)) } }
    Connections {
        target: pointer
        function onBack() { window.backOnce() }
        function onChanged() {
            const ok = pads.buttons.ok || qsTr("OK")
            if (pointer.holds) notes.say({ topic: "pointer", icon: "input-mouse", title: qsTr("The button stays down"), text: qsTr("Move the arrows to draw or drag. %1 lets go.").arg(ok) })
            if (!pointer.on || window.pointed.includes(pointer.app)) return
            window.pointed = [...window.pointed, pointer.app]
            pointer.toMiddle()
            notes.say({ topic: "pointer", icon: "input-mouse", title: qsTr("The arrows move a pointer"), text: qsTr("%1 presses. Hold it to draw. The quick menu can switch this off.").arg(ok) })
        }
    }
    // Back does nothing in some apps, and whoever only knows Back is stuck there.
    property string inFront: windows.front
    // The menu is where it leads. An alarm and the PIN stand in the same place.
    readonly property bool wayCovered: menu.open || pinPage.open || ringing.open
    onWayCoveredChanged: if (wayCovered) notes.drop("way")
    property string wayOutOf: ""       // the app that the note is about, which may open more windows
    onInFrontChanged: {
        onlyOnce()
        const app = windows.open.find(one => one.window === inFront)
        if (!app || (app.id || app.icon) !== wayOutOf) notes.drop("way")
        // Later, once the rows know of a new window.
        if (app && front === home) Qt.callLater(() => { if (app.window === windows.front) home.leftFor(app) })
        theWay.restart()
    }
    Timer {
        id: theWay
        interval: 4000
        onTriggered: {
            // Not over a question, an alarm or something else that is being said: once those are gone.
            if (window.wayCovered || (notes.note && !notes.note.stays)) { restart(); return }
            const app = windows.atHome || window.shut ? null : windows.open.find(one => one.window === windows.front)
            if (app && app.id && pointer.tellsOfIt(app.id)) {
                window.wayOutOf = app.id
                notes.say({ topic: "way", icon: "input-mouse", title: qsTr("%1 was made for a mouse").arg(apps.about(app.id).name || app.name), text: qsTr("If the arrows do nothing, hold Home. The quick menu has a pointer that they can move."), waits: true })
                return
            }
            // A window that no app is known by has its own name there. With the pointer Back says so itself.
            if (app && !Games.deaf(app.id) && !pointer.backUnknown && apps.tellsTheWay(app.id || app.icon, family.who)) {
                window.wayOutOf = app.id || app.icon
                const mouse = app.id && pointer.able && !pointer.on ? "\n" + qsTr("If the arrows do nothing, the quick menu has a pointer.") : ""
                notes.say({ topic: "way", icon: "go-home", title: pads.buttons.ok && !pads.buttons.home ? qsTr("The middle button leads to the home screen") : qsTr("Home leads to the home screen"), text: (tv.found && !pads.buttons.ok ? qsTr("Back may do nothing in this app. On the TV's own remote, hold Back.") : qsTr("Back may do nothing in this app. What you leave stays open.")) + mouse })
            }
        }
    }
    PinPage { id: pinPage; screen: window.screen; after: ringing.open ? ringing : null }
    // Above the menu, which goes, and under the PIN, which keeps the keys.
    Ringing { id: ringing; screen: window.screen; pinFirst: pinPage.open; 
        onOpenChanged: {
            if (open) { menu.hide(); if (keys.resting) { window.lit = true; keys.resting = false } }
            else if (window.lit) keys.resting = true
        }
        onUsed: { window.lit = false; window.someoneIsHere() }
    }
    Connections {
        target: bells
        // What did not ring, as the device was off. The app says it too, until somebody has read it there.
        function onChanged() {
            const missed = bells.missed.filter(one => !one.rang), key = JSON.stringify(missed)
            if (missed.length && key !== window.missed) notes.say({ icon: "io.github.oncrumpet.weather", title: missed[0].kind === "timer" ? qsTr("A timer did not ring") : qsTr("The alarm for %1 did not ring").arg(bells.written(missed[0].minutes)), text: qsTr("This device was off or asleep.") })
            window.missed = key
        }
    }
    property string missed: "[]"
    // Only while somebody can see it.
    Timer { interval: 60000; repeat: true; triggeredOnStart: true; running: windows.atHome && !keys.resting; onTriggered: bells.lookOut() }
    // Which of our windows has the remote, or none while that is with an app.
    readonly property var spoken: keys.resting ? null : pinPage.open ? pinPage : ringing.open ? ringing : menu.open ? menu : windows.atHome && !starting.shown ? window : null
    Reader { id: reader; busy: pinPage.open; window: window.spoken }
    // An app that opens speaks for itself, or not at all: at least its name is said.
    Connections { target: apps; function onStartingChanged() { if (apps.starting.id && !apps.starting.again) reader.tell([apps.starting.name]) } }
    // Somebody with a controller in their hands would think that the game is broken.
    Connections { target: apps; function onStartingChanged() { const game = Games.find(apps.starting.id); if (game && !apps.starting.again && game.pad && pads.buttons.ok) notes.say({ topic: "pad", icon: "input-gaming", title: game.name, text: game.pad }) } }
    // The controller itself often shows nothing, and some take a while. One with a loose cable is not said again and again.
    property var padSaid: ({ name: "", left: 0 })
    Connections {
        target: pads
        function onUnplugged() { window.padSaid = { name: window.padSaid.name, left: Date.now() }; notes.drop("plugged") }
        function onPlugged(name, buttons) {
            const again = name === window.padSaid.name && Date.now() - window.padSaid.left < 180000
            window.padSaid = { name: name, left: window.padSaid.left }
            if (again) return
            const leads = !buttons.ok ? "" : buttons.home ? qsTr("Home leads to the home screen") : qsTr("The middle button leads to the home screen")
            notes.say({ topic: "plugged", icon: "input-gaming", title: qsTr("A controller is connected"), text: [name, leads].filter(one => one).join("\n") })
        }
    }
    // What apps say, to read later. Over a film it waits until nobody is disturbed any more. Listen is in front for its
    // music, and nobody looks at that all the time.
    Inbox {
        id: mail
        when: device.messages
        film: window.filmPlays || (filmEnds.running && !windows.atHome)
        // Nobody needs to be led to what is on the screen already.
        onUnseenChanged: if (!unseen) notes.drop("missed")
    }
    readonly property string frontApp: { const its = windows.open.find(one => one.window === windows.front); return its ? its.id : "" }
    readonly property bool filmPlays: !windows.atHome && playing.inFront && frontApp !== home.radio
    // Some stop for a moment to load, or between two parts.
    Timer { id: filmEnds; interval: 10000 }
    onFilmPlaysChanged: if (!filmPlays) filmEnds.restart()
    Timer {
        interval: 1500
        running: notes.calm && window.stage === "grown" && mail.missed.length > 0 && !settings.shown
        onTriggered: {
            const all = mail.missed
            if (all.length === 1) notes.say({ topic: "missed", icon: all[0].icon, title: all[0].title, text: all[0].text })
            else notes.say({ topic: "missed", icon: "dialog-information", title: qsTr("New messages: %1").arg(all.length), text: qsTr("The bell at the top leads to them.") })
            mail.tell()
        }
    }
    Notes { id: notes; inbox: mail; screen: window.screen; seen: magnified.visible ? magnified.seen : null; menuOpen: menu.open; calm: windows.atHome && !window.wayCovered && !window.shut && !window.tvOff && !keys.resting && !starting.shown && !sheet.shown && !keyboard.visible && !listening.visible; onNoteChanged: if (note && !note.again) reader.tell([note.title, note.text], note.id) }

    property string cameFrom: ""       // the window that asked for a page of the settings
    function goToApp(id) {
        closeAll()
        const page = !settings.visible ? front : starting.shown ? starting : settings
        page.forceActiveFocus() // What was closed had the keys, and they go to nobody by themselves.
        const open = windows.windowOf(id)
        if (open) { windows.goTo(open); return }
        if (apps.starting.id === id) return
        apps.leave() // What was asked for before stays behind.
        // From the home screen, where it says that the app is on its way.
        if (windows.atHome) { apps.start(id); return }
        comingHome.then = id
        comingHome.restart()
        windows.goHome()
    }
    Timer { id: comingHome; property string then: ""; interval: 10000; onTriggered: then = "" }
    // Crumpet Help (src/door.h) asks what there is, and to be led there.
    Binding { target: door; property: "pages"; value: window.stage === "grown" ? settings.sections.map(section => section.name) : [] }
    Binding { target: door; property: "apps"; value: window.stage === "grown" ? [...apps.home, ...apps.others].map(app => app.id) : [] }
    Binding { target: door; property: "busy"; value: pinPage.open }
    Binding { target: door; property: "now"; value: [...(network.kind === "none" ? ["offline"] : []), ...(sound.works && (sound.muted || sound.volume === 0) ? ["silent"] : [])] }
    Connections {
        target: door
        function onAsked(what) {
            const from = windows.front
            window.closeAll()
            if (!settings.sections.some(section => section.name === what)) { window.goToApp(what); return }
            window.settingsFrom(from, what)
        }
    }

    function settingsFrom(from, section) {
        const before = from || (settings.shown ? cameFrom : "") // The settings, once more from the menu over them.
        closeAll()
        comingHome.then = ""
        apps.leave() // An app on its way would hide the settings.
        windows.goHome()
        showSettings(section)
        cameFrom = before
    }
    // From the settings to another app: Back in them no longer leads to the one before.
    readonly property bool away: !windows.atHome
    onAwayChanged: if (away) cameFrom = ""
    function showHome() { cameFrom = ""; settings.shown = false; childHome.leave(); front.forceActiveFocus() }

    // Somebody else gets the remote. Between children it can need the PIN.
    function other() {
        if (family.child && family.rules.ask_to_swap) withPin(qsTr("Who is next?"), qsTr("A grown-up enters the PIN first."), handOver.begin)
        else handOver.begin()
    }
    property bool asking: false        // the PIN page asks for one of these, not for polkit
    /// Runs `then` once a grown-up has entered the PIN. What that allows ends with family.lock.
    function withPin(title, text, then, trouble) {
        if (pinPage.open && !asking) pinPage.leave()
        asking = true
        pinPage.ask({ title: title, text: text, trouble: trouble || "", leaves: () => asking = false, does: pin => family.ask({ do: "unlock", pin: pin }, why => {
            // Whoever typed it has left meanwhile.
            if (!asking) { if (!why) lock(); return }
            if (why) { withPin(title, text, then, why); return }
            asking = false
            pinPage.done()
            then()
        }) })
    }
    function lock() { family.ask({ do: "lock" }) }
    SystemPin { id: pinTalk; page: pinPage; onBusyChanged: window.asking = busy; onFailed: why => window.say(why) }
    function giveTime() {
        const child = family.child
        if (!child) return
        const give = minutes => () => family.ask({ do: "more", who: child.id, minutes: minutes }, trouble => { lock(); say(trouble) })
        Child.held(grownUp.ask)({ title: qsTr("More time for %1").arg(child.name), text: qsTr("Only today."), no: lock, choices: [15, 30, 60, 1440].map(m => ({ label: m === 1440 ? qsTr("The rest of the day") : Child.minutes(m), sign: "clock", run: give(m) })) })
    }
    function takeApp(app) {
        const child = family.child
        if (!child || !child.apps.includes(app.id)) { lock(); return }
        const since = leavings
        taking = true
        Child.ungrant(child, app, grownUp.ask, trouble => {
            // Nobody has to be told that it is not theirs.
            if (!trouble) settling.restart()
            taking = false
            Child.goOn(grownUp, child.id, since, trouble)
        }, () => { taking = false; lock() })
    }
    // What a grown-up does on the page of a child.
    readonly property var grownUp: ({
        open: () => { const there = windows.windowOf(Child.casting); if (there) windows.goTo(there); else apps.start(Child.casting) },
        pin: then => withPin(qsTr("A film from a phone"), qsTr("A grown-up enters the PIN. Then a phone, tablet or computer can show it here."), then),
        always: (child, then) => withPin(qsTr("Always without the PIN?"), qsTr("With the PIN once more, a grown-up lets %1 show films from the same phone from now on.").arg(child.name), then),
        start: id => apps.start(id),
        ask: what => { sheet.from = front; sheet.ask(what) }, lock: lock, say: say, visit: () => leavings })
    function say(trouble) { if (trouble) notes.say({ icon: "dialog-warning", title: qsTr("That did not work"), text: trouble }) }
    function showSettings(section) { if (stage !== "grown") return; cameFrom = ""; settings.shown = true; settings.show(section) }
    // Leaving it with Back is not "All right": it is still there then.
    // It acts on what it shows: something may have changed since it opened. The news
    // stays until that worked: it may want a PIN that nobody knows.
    function explain(news) {
        const added = [...device.added] // A copy, or it would change too.
        const free = device.update !== "installing" && device.update !== "busy"
        sheet.from = home
        sheet.ask({ title: news.title, text: news.text, choices: [
            { label: qsTr("All right"), sign: "check", run: () => device.seenNews(news.id) },
            ...(news.kind === "pin_off" && systemPin.can ? [{ label: qsTr("Choose a new PIN"), sign: "lock", run: () => pinTalk.first() }] : []),
            ...(free && news.kind === "held_back" && device.knowsWhich ? [{ label: added.length > 1 ? qsTr("Remove them and update") : qsTr("Remove it and update"), sign: "update",
                about: added.join(", "), run: () => { device.updateWithout(added); window.showSettings("system") } }] : []),
            ...(free && news.kind === "held_back" ? [{ label: qsTr("Go back to the tested system"), sign: "restart",
                about: qsTr("Takes away everything that was added. Your files stay."), run: () => { device.useTested(); window.showSettings("system") } }] : []),
            ...(free && news.kind === "went_back" ? [{ label: qsTr("Try version %1 again").arg(news.version), sign: "update",
                about: qsTr("At the next restart. If it does not work, this device goes back by itself."), run: () => device.tryAgain() }] : [])] })
    }
    // Left without a choice, so that no PIN goes on counting.
    property int leavings: 0
    function closeAll() { leavings++; sheet.from = null; sheet.leave(); keyboard.from = null; if (keyboard.visible) keyboard.hide(); listening.from = null; listening.hide(); menu.hide() }
    function power() {
        sheet.from = front
        sheet.ask({ title: qsTr("Power"), choices: [
            ...Bedtimes.offer(bedtime, window.shut, () => menu.showBedtime()),
            { label: qsTr("Sleep"), sign: "sleep", run: () => device.sleep() },
            { label: qsTr("Restart"), sign: "restart", run: () => device.restart() },
            { label: qsTr("Turn off"), sign: "power", run: () => device.turnOff() }] })
    }
    function remove(app) {
        const along = apps.goesAlong(app.id)
        // Nobody knows which website it shows by now.
        const browser = app.entryOnly && app.web === "own" ? windows.windowOf(home.browser) : ""
        const away = () => {
            if (!apps.has(app.id)) return false // Crumpet Market was faster.
            notes.say({ topic: app.id, icon: app.icon, title: qsTr("Removing %1").arg(app.name), stays: true })
            home.removing(app)
            apps.uninstall(app.id)
            return true
        }
        sheet.from = home
        sheet.ask({ title: qsTr("Remove %1 from this TV?").arg(app.name), icon: app.icon,
            text: (along.length ? qsTr("This also removes %1.").arg(along.join(", ")) + " " : "") + (app.entryOnly ? qsTr("It is then gone from the home screen. If you signed in on the website, you still are. Crumpet Market still shows it as added. To add it again, remove it there first.") : app.flatpak ? qsTr("You can add it again from Crumpet Market. What it saved stays on this device.") : qsTr("You can add it again from Crumpet Market. You may have to sign in again.")), choices: [
            { label: qsTr("Leave it as it is"), sign: "close" },
            { label: qsTr("Remove it"), sign: "bin", danger: true, about: browser ? qsTr("Its page may still be open in Crumpet Browser.") : "", run: away }] })
    }
    function options(app, isWindow, group) {
        const afresh = app.web && home.goesOn(app) ? [{ label: qsTr("Start from its first page"), sign: "restart", run: () => home.begin(app, true) }] : []
        if (app.idea) {
            sheet.from = home
            sheet.ask({ title: app.name, text: app.about, choices: [
                { label: qsTr("Open"), sign: "open", run: () => home.begin(app) }, ...afresh,
                { label: qsTr("Take it off this row"), sign: "minus", about: device.suggests ? qsTr("It goes back to “Get started”.") : qsTr("It can come back under Settings, Home screen."), run: () => device.like(app.id, false) }] })
            return
        }
        if (group === "start") {
            sheet.from = home
            sheet.ask({ title: app.name, text: app.about, choices: [
                { label: qsTr("Open"), sign: "open", run: () => home.begin(app) }, ...afresh,
                ...(app.web || app.station || app.offered ? [{ label: qsTr("Put it on the first row"), sign: "plus", run: () => device.like(app.id, true) }] : []),
                { label: qsTr("Take it off this row"), sign: "minus", run: () => device.refuse(app.id) },
                { label: qsTr("Take this row away"), sign: "minus", about: qsTr("It can come back under Settings, Home screen."), run: () => device.suggests = false }] })
            return
        }
        const open = app.window || windows.windowOf(app.id)
        const choices = [{ label: open ? qsTr("Go to it") : qsTr("Open"), sign: "open", run: () => open ? windows.goTo(open) : apps.start(app.id) }]
        if (open) choices.push({ label: qsTr("Close it"), sign: group === "child" ? "stop" : "close", run: () => isWindow ? windows.close(open) : windows.closeApp(open) })
        if (group === "child") {
            sheet.from = childHome
            const drawing = Games.drawn(app).sign   // the picture they know it by
            choices.push({ label: qsTr("Put it away"), sign: "away", about: qsTr("You get it back with the plus."), run: () => { if (open) windows.closeApp(open); childHome.putAside(app, true) } })
            // A child who opens it by mistake, or does not like it, is told whom to fetch.
            choices.push({ label: qsTr("Take it away"), sign: "grownup", about: qsTr("A grown-up does that, with the PIN."), run: () => withPin(qsTr("Take %1 away from %2?").arg(app.name).arg(family.child.name), qsTr("A grown-up enters the PIN first."), () => takeApp(app)) })
            sheet.ask({ title: app.name, text: [app.about, (Games.find(app.id) || {}).pad, Child.saves(app) ? qsTr("Each child has saved games of their own.") : ""].filter(text => text).join(". ").replace(/\.\. /g, ". "), icon: drawing ? "" : app.icon, signs: drawing ? [drawing] : [], choices: choices })
            return
        }
        if (group === "home") {
            if (apps.home.length > 1) choices.push({ label: qsTr("Move it"), sign: "right", run: () => {
                // It stood in front because somebody likes it. From there it goes where they want it.
                if (home.liked.some(one => one.id === app.id)) { for (let at = apps.home.findIndex(one => one.id === app.id); at > 0; at--) apps.move(app.id, -1); device.like(app.id, false) }
                home.moving = app.id
            } })
            choices.push({ label: qsTr("Take it off this row"), sign: "minus", about: qsTr("It stays installed, under More apps."), run: () => { device.like(app.id, false); apps.removeFromHome(app.id) } })
        } else if (!isWindow) {
            choices.push({ label: qsTr("Put it on the first row"), sign: "plus", run: () => apps.addToHome(app.id) })
        }
        if (app.flatpak) choices.push({ label: qsTr("See it in Crumpet Market"), sign: "market", about: qsTr("To update it or take it off this device."), run: () => {
            apps.showInMarket(app.id)
            const there = windows.windowOf("io.github.oncrumpet.market")
            if (there) windows.goTo(there)
        } })
        if (app.removable) choices.push({ label: qsTr("Remove it from this TV"), sign: "bin", danger: true, run: () => remove(app) })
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
            apps.leave()
            // From an app it leads home as one left it, or to that app: see leftFor(). At home it leads to the first app.
            if (wasHome) front.toStart()
            windows.goHome()
        }
        function onBack() { window.backOnce() }
        function onMenu() { if (pinPage.open || ringing.open || window.shut) return; if (menu.open) menu.hide(); else menu.show() }
    }
    Connections {
        target: agent
        function onAsked(title, text, trouble) {
            // One question at a time. This one was not asked by who is typing.
            if (window.asking) { Qt.callLater(agent.cancel); onRefused(qsTr("Refused: something else needed the PIN at the same time.")); return }
            menu.hide()
            keys.resting = false
            pinPage.ask({ title: title, text: text, trouble: trouble, does: pin => agent.answer(pin), leaves: () => agent.cancel() })
        }
        function onRefused(why) { if (pinPage.open && !pinPage.checking && !pinPage.late) pinPage.trouble = why; else window.say(why) }
        function onEnded() { if (!window.asking) pinPage.over() }
        function onCouldNot(message) { notes.say({ icon: "dialog-warning", title: qsTr("That needs a password, which this device does not have"), text: message }) }
    }
    Connections {
        target: windows
        function onCameHome(closed) {
            idle.restart()
            alone.someone()
            const next = comingHome.then
            comingHome.then = ""
            home.arrived(closed)
            if (next) apps.start(next)
        }
        function onClosing(name) { notes.say({ icon: "clock", title: qsTr("Closing %1").arg(name), text: qsTr("This can take a moment, or it has a question for you.") }) }
        // An app that was still starting, or that a program brought up.
        function onChanged() { if (window.shut && !windows.atHome) windows.goHome() }
        function onOpening(id) { const app = apps.about(id); notes.say({ topic: "opening " + id, icon: app.icon, title: qsTr("Opening %1").arg(app.name), text: qsTr("The first time can take a few minutes."), stays: true }) }
        function onOpened(id) { notes.drop("opening " + id) }
        function onOpenedNothing(id) { notes.drop("opening " + id); apps.couldNotStart(apps.about(id).name || id, "", false) }
        function onStillOpen(name) { apps.arrived(); notes.say({ icon: "dialog-information", title: qsTr("%1 is still open for somebody else").arg(name), text: qsTr("A grown-up can close it on their own home screen.") }) }
        function onRefused(name) { if (family.child && !taking && !settling.running) notes.say({ icon: "dialog-information", title: qsTr("%1 is not one of your apps").arg(name), text: qsTr("A grown-up can add it: press the plus on your home screen.") }) }
    }
    Connections {
        target: family
        function onSoonOver(minutes) { notes.say({ icon: "clock", title: minutes === 1 ? qsTr("One more minute") : qsTr("%1 more minutes").arg(minutes), text: minutes === 1 ? "" : qsTr("Then it is over for today.") }) }
    }
    // A grown-up hears it once, after the PIN. Until then nobody is let in.
    Timer {
        interval: 1000
        running: window.stage === "grown" && !!family.rules.lost
        onTriggered: {
            sheet.from = window.front
            sheet.ask({ title: qsTr("The children's profiles could not be read"), text: qsTr("The storage may be damaged. The children have to be added again in Settings."), choices: [
                { label: qsTr("All right"), sign: "check", run: () => family.ask({ do: "set" }, trouble => window.say(trouble)) }] })
        }
    }
    // Whoever chose that on the setup's last page. The family's service takes a moment.
    property string next: place.takeNext()
    Timer {
        interval: 100
        running: window.next !== "" && window.stage === "grown" && settings.sections.some(one => one.name === window.next)
        onTriggered: { const next = window.next; window.next = ""; if (windows.atHome) window.showSettings(next) }
    }
    // Nobody is there: this is not a child's time.
    Binding { target: family; property: "away"; value: (keys.resting || window.lit) && windows.atHome }
    Connections {
        target: tv
        function onTurnedOff(shown) {
            if (!shown || !family.children.length) return
            windows.goHome()
            keys.resting = true
            // Whoever turns the TV on next may be somebody else, as after a start.
            if (window.stage === "grown" && family.rules.ask_first) handOver.begin()
        }
    }
    Connections {
        target: apps
        function onCame(id) { notes.say({ topic: id, calm: true, icon: "dialog-ok", title: qsTr("%1 is here").arg((Games.find(id) || { name: id }).name) }) }
        function onCouldNotAdd(id) { notes.say({ topic: id, icon: "dialog-warning", title: qsTr("%1 did not come").arg((Games.find(id) || { name: id }).name), text: qsTr("Is this device online, and is there room on it? Try it again where it was allowed.") }) }
        function onCouldNotStart(name, why, runs) { notes.say(runs ? { icon: "clock", title: qsTr("%1 is still starting").arg(name), text: qsTr("It opens by itself when it is ready.") } : { icon: "dialog-warning", title: qsTr("%1 did not open").arg(name), text: why || qsTr("It may still be starting, and then opens by itself. If not, try it once more.") }) }
        function onGone(id, name, asked) {
            windows.closeRemoved(id, name, asked)
            notes.drop(id) // "It is here" may still wait to be said.
            if (asked) notes.say({ topic: id, icon: "dialog-ok", title: qsTr("%1 was removed").arg(name) })
        }
        function onCouldNotRemove(id, name) { notes.say({ topic: id, icon: "dialog-warning", title: qsTr("%1 is still here").arg(name), text: qsTr("It could not be removed. Crumpet Market can try it too.") }) }
    }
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
