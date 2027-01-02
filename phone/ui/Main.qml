import QtQuick
import "../ui"

Window {
    id: window
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    title: "Crumpet Home"
    // Not "full screen": KWin puts such a window over an open app when anything else of the same
    // program is touched. The bar and the strip draw what is behind them, so it looks whole.
    visibility: Window.Maximized
    flags: Qt.Window | Qt.FramelessWindowHint
    color: Look.ground
    width: 390
    height: 780
    Size { wide: Math.min(window.screen.width, window.screen.height) }

    // Everything the parts have to know of each other.
    property var news: []              // notifications, newest first
    property bool quiet: false         // they are kept, but do not pop up
    readonly property bool covered: starting.shown || sheet.shown || page.shown || drawer.openness > 0.9

    Backdrop { from: bar.height; whole: window.screen.height }
    // While the screen is locked, KWin 6.8 makes this window as high as if there were no bar and no
    // strip, and may leave it so. It then reaches under the strip, and the lowest icons were cut off.
    // Asking KWin again made it worse: a window that is changed while locked stays small.
    Item {
        id: room
        width: parent.width
        height: Math.min(parent.height, window.screen.height - bar.height - strip.height)
        Home {
            id: home
            anchors.fill: parent
            opacity: page.shown ? 0 : 1 - drawer.openness
            visible: opacity > 0
            scale: 1 - 0.06 * drawer.openness
            onOpened: (app, item) => window.open(app)
            onMore: (app, group) => window.options(app, group)
            onPulled: way => drawer.pull(way)
            onReleased: (way, speed) => drawer.settle(way, speed)
            onSearch: { drawer.show(); drawer.type() }
            onDown: shade.show()
            onExplain: news => window.explain(news)
        }
        Drawer {
            id: drawer
            anchors { left: parent.left; right: parent.right }
            height: parent.height
            onOpened: app => window.open(app)
            onMore: app => window.options(app, "drawer")
        }
        Pages {
            id: page
            anchors.fill: parent
            onAsk: what => sheet.ask(what)
            pad: pinPad
            sheet: sheet
            onTell: (title, text) => window.say(title, text)
            onPractise: lesson.begin()
        }
        Ask { id: sheet; anchors.fill: parent }
    }

    Bar { id: bar; screen: window.screen; news: window.news; quiet: window.quiet; shade: shade; lesson: lesson; covered: window.covered }
    Beside { screen: window.screen; atLeft: true }
    Beside { screen: window.screen; atLeft: false }
    Lesson { id: lesson; screen: window.screen; above: bar.height }
    Strip { id: strip; screen: window.screen; switcher: switcher; lesson: lesson; covered: window.covered; onHome: window.goHome() }
    Switcher { id: switcher; screen: window.screen; above: bar.height; onHome: windows.goHome() }
    Shade {
        id: shade
        screen: window.screen
        news: window.news
        quiet: window.quiet
        onQuieter: quiet => window.quiet = quiet
        onSettings: section => { window.goHome(); page.show(section) }
        onAnswered: (item, key) => window.answer(item, key)
        onDropped: item => window.drop(item.id, true)
        onDroppedAll: { for (const n of window.news) notices.gone(n.id, true); window.news = [] }
        onOff: powerMenu.open()
    }
    Glance { id: glance; screen: window.screen; above: bar.height; shadeOpen: shade.openness > 0; ringing: window.news.find(n => n.rings) || null; onAnswered: (item, key) => window.answer(item, key); onDropped: item => window.drop(item.id, true) }
    PinPad { id: pinPad; screen: window.screen; above: bar.height }
    PowerMenu { id: powerMenu; screen: window.screen }
    // The forecast is only asked for while somebody can see it.
    Timer { interval: 60000; repeat: true; triggeredOnStart: true; running: windows.atHome && !power.locked; onTriggered: bells.lookOut() }

    function goHome() {
        // From an app it leads home as one left it. At home it closes what is open there.
        if (windows.atHome) { sheet.leave(); drawer.hide(); page.hide() }
        shade.hide()
        apps.arrived()   // Nobody waits for an app that hangs while it starts.
        windows.goHome()
    }
    function open(app) {
        const there = app.window || windows.windowOf(app.id)
        if (there) windows.goTo(there)
        else apps.start(app.id)
    }
    function options(app, group) {
        const there = windows.windowOf(app.id), onHome = apps.home.some(a => a.id === app.id)
        const choices = []
        if (there) choices.push({ label: qsTr("Close it"), sign: "close", run: () => windows.close(there) })
        if (onHome) choices.push({ label: qsTr("Take it off the home screen"), sign: "minus", about: qsTr("It stays installed, in the list of all apps."), run: () => apps.removeFromHome(app.id) })
        else choices.push({ label: qsTr("Put it on the home screen"), sign: "plus", run: () => apps.addToHome(app.id) })
        if (app.flatpak) choices.push({ label: qsTr("See it in Crumpet Market"), sign: "market", about: qsTr("To update it or take it off this phone."), run: () => apps.showInMarket(app.id) })
        sheet.ask({ title: app.name, text: app.about || "", icon: app.icon, choices: choices })
    }
    /// What the last update did, and what can be done about it.
    // It acts on what it shows: something may have changed since it opened. The news
    // stays until that worked: it may want a PIN that nobody knows.
    function explain(news) {
        const added = [...device.added] // A copy, or it would change too.
        const free = device.update !== "installing" && device.update !== "busy"
        sheet.ask({ title: news.title, text: news.text || "", choices: [
            { label: qsTr("All right"), sign: "check", run: () => device.seenNews(news.id) },
            ...(news.kind === "pin_off" && systemPin.can ? [{ label: qsTr("Choose a new PIN"), sign: "lock", run: () => page.systemTalk.set() }] : []),
            ...(free && news.kind === "held_back" && device.knowsWhich ? [{ label: added.length > 1 ? qsTr("Remove them and update") : qsTr("Remove it and update"), sign: "update",
                about: added.join(", "), run: () => { device.updateWithout(added); page.show("system") } }] : []),
            ...(free && news.kind === "held_back" ? [{ label: qsTr("Go back to the tested system"), sign: "restart",
                about: qsTr("Takes away everything that was added. Your files stay."), run: () => { device.useTested(); page.show("system") } }] : []),
            ...(free && news.kind === "went_back" ? [{ label: qsTr("Try version %1 again").arg(news.version), sign: "update",
                about: qsTr("At the next restart. If it does not work, this device goes back by itself."), run: () => device.tryAgain() }] : [])] })
    }
    function say(title, text) { glance.say({ id: 0, icon: "dialog-information", title: title, text: text, urgent: false, answers: [], entry: "" }) }
    function drop(id, byPerson) {
        if (!news.some(n => n.id === id)) return
        news = news.filter(n => n.id !== id)
        if (byPerson) notices.gone(id, true)
    }
    function answer(item, key) {
        shade.hide()
        // Without an answer of its own, touching it opens the app that said it.
        if (key !== "default" || item.answers.includes("default")) notices.answer(item.id, key)
        else if (item.entry) { const there = windows.windowOf(item.entry); if (there) windows.goTo(there); else apps.start(item.entry) }
        // A finger beside "Accept" must not make the call go away.
        if (key !== "default" || !item.rings) drop(item.id, true)
    }

    Connections {
        target: notices
        function onShown(id, icon, title, text, urgent, answers, entry, rings) {
            const item = { id: id, icon: icon, title: title, text: text, urgent: urgent, answers: answers, entry: entry, rings: rings, time: device.time }
            const known = window.news.some(n => n.id === id)
            window.news = known ? window.news.map(n => n.id === id ? item : n) : [item, ...window.news].slice(0, 50)
            if (!rings && (!window.quiet || urgent)) glance.say(item)
        }
        function onWithdrawn(id) { window.news = window.news.filter(n => n.id !== id); glance.withdraw(id) }
    }
    Connections { target: keys; function onHome() { pinPad.leave(); window.goHome() } function onMenu() { shade.openness ? shade.hide() : shade.show() } }
    Connections { target: power; function onMenu() { powerMenu.open() } function onCouldNot(why) { window.say(qsTr("The phone could not be locked"), why) } function onChanged() { if (power.locked) { shade.hide(); powerMenu.close(); pinPad.leave() } } }
    Connections {
        target: agent
        function onAsked(title, text, trouble) {
            // One question at a time. This one was not asked by who is typing.
            if (page.typing) { Qt.callLater(agent.cancel); onRefused(qsTr("Refused: something else needed the PIN at the same time.")); return }
            pinPad.ask({ title: title, text: text, trouble: trouble, does: pin => agent.answer(pin), leaves: () => agent.cancel() })
        }
        function onRefused(why) { if (pinPad.visible && !pinPad.checking && !pinPad.late) pinPad.trouble = why; else window.say(qsTr("That did not work"), why) }
        function onEnded() { if (!page.typing) pinPad.over() }
        function onCouldNot(message) { window.say(qsTr("That needs a password, which this phone does not have"), message) }
    }
    Connections { target: turning; function onCouldNot(why) { window.say(qsTr("The screen could not be changed"), why) } }
    Connections { target: lights; function onCouldNot(why) { window.say(qsTr("That light could not be changed"), why) } }
    Connections { target: device; function onCouldNot(what) { window.say(qsTr("That did not work"), what) } }
    Connections { target: apps; function onCouldNotStart(name, why, runs) { window.say((runs ? qsTr("%1 is still starting") : qsTr("%1 did not open")).arg(name), runs ? qsTr("It opens by itself when it is ready.") : why) } }
    Starting { id: starting; screen: window.screen }
}
