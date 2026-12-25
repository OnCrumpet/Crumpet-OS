// The first page, a folder over it, and over that the choice of a place for what is copied or
// moved. Back leads to where one came from, and from the first page out of the app.
import QtQuick
import "../ui"

Window {
    id: window
    title: qsTr("Files")
    visible: true
    visibility: Window.FullScreen
    color: Look.ground
    width: 1920
    height: 1080
    Binding { target: Look; property: "lines"; value: Math.min(window.height, window.width * 9 / 16) }

    property string page: "start"
    property var trail: []              // The folders one came through: { path, stay }
    property var goal: null             // { moves, items } while a place is chosen
    property var goalTrail: []
    readonly property Item current: ({ start: start, folder: folder, target: target })[page]

    function show(name) { page = name; current.forceActiveFocus() }
    function openFolder(path, stay) {
        if (page === "folder" && folder.path) trail = [...trail, { path: folder.path, stay: folder.stay }]
        else trail = []
        folder.enter(path, stay || "")
        show("folder")
    }
    /// For another app, or a second start with a folder.
    function showItem(path, stay) {
        if (sheet.visible) sheet.hide()
        if (keyboard.visible) keyboard.hide()
        goal = null
        trail = []
        folder.enter(path, stay)
        show("folder")
    }
    function back() {
        if (page === "target") {
            if (goalTrail.length) { const last = goalTrail[goalTrail.length - 1]; goalTrail = goalTrail.slice(0, -1); target.enter(last.path, last.stay) }
            else { goal = null; target.leaveIt(); show("folder") }
        } else if (page === "folder") {
            if (trail.length) { const last = trail[trail.length - 1]; trail = trail.slice(0, -1); folder.enter(last.path, last.stay) }
            else { folder.leaveIt(); places.soon(); show("start") }
        } else if (work.busy) {
            ask({ title: work.text, text: qsTr("The Home button leaves this running."), choices: [
                { label: qsTr("Stay here"), sign: "check" }, { label: qsTr("Stop it and close"), sign: "close", danger: true, run: () => Qt.quit() }] })
        } else Qt.quit()
    }
    function ask(what) { sheet.from = current; sheet.ask(what) }
    function type(what) { keyboard.from = current; keyboard.ask(what); if (what.text) { keyboard.text = what.text; keyboard.upper = false } }

    /// Where shall it go?
    function askPlace(moves, items) {
        ask({ title: moves ? qsTr("Move to") : qsTr("Copy to"), text: items.length === 1 ? places.nameOf(items[0]) : "", choices:
            places.targets().map(place => ({ label: place.name, about: place.about || "", sign: place.sign, kind: "go", run: () => {
                window.goal = { moves: moves, items: items }
                window.goalTrail = []
                target.enter(place.path, "")
                target.toKnobs()
                window.show("target")
            } })) })
    }
    function askAddress() {
        type({ title: qsTr("Address of the computer, such as nas or 192.168.1.20"), finish: qsTr("Open"), least: 1, digits: true, address: true, done: typed => {
            const address = network.addressOf(typed)
            if (address) window.openFolder(address)
            else note.say(qsTr("“%1” cannot be opened as an address.").arg(typed))
        } })
    }
    function askPassword(address, page) {
        type({ title: qsTr("Name of the account on %1").arg(places.nameOf("smb://" + address.split("/")[2])), finish: qsTr("Next"), least: 1, text: network.userFor(address), done: user =>
            Qt.callLater(type, { title: qsTr("Password of %1").arg(user), finish: qsTr("Next"), secret: true, done: password =>
                Qt.callLater(ask, { title: qsTr("Remember the password on this device?"), choices: [
                    { label: qsTr("Remember it"), sign: "check", run: () => { network.signIn(address, user, password, true); page.again() } },
                    { label: qsTr("Only until Files is closed"), sign: "clock", run: () => { network.signIn(address, user, password, false); page.again() } }] }) }) })
    }

    StartPage {
        id: start
        anchors.fill: parent
        focus: true
        visible: window.page === "start"
        onOpened: path => window.openFolder(path)
        onLeave: window.back()
        onAsk: what => window.ask(what)
        onShowIn: path => window.openFolder(places.folderOf(path), path)
    }
    FolderPage {
        id: folder
        anchors.fill: parent
        visible: window.page === "folder"
        onOpened: path => window.openFolder(path)
        onLeave: window.back()
        onAsk: what => window.ask(what)
        onType: what => window.type(what)
        onPlace: (moves, items) => window.askPlace(moves, items)
        onAddress: window.askAddress()
        onPassword: address => window.askPassword(address, folder)
    }
    FolderPage {
        id: target
        anchors.fill: parent
        goal: window.goal
        targets: true
        visible: window.page === "target"
        onOpened: path => { window.goalTrail = [...window.goalTrail, { path: target.path, stay: target.stay }]; target.enter(path, "") }
        onLeave: window.back()
        onAsk: what => window.ask(what)
        onType: what => window.type(what)
        onPassword: address => window.askPassword(address, target)
        onChosen: {
            const goal = window.goal, path = target.path
            window.goal = null
            target.leaveIt()
            folder.endChoosing()
            window.show("folder")
            folder.toList()
            if (goal.moves) work.move(goal.items, path)
            else work.copy(goal.items, path)
        }
    }
    Sheet { id: sheet; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }
    Keyboard { id: keyboard; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }

    // What is being done and how far it is, or how it ended.
    Rectangle {
        id: note
        property string said
        readonly property bool working: work.busy && work.text !== "" && slow.passed
        function say(text) { said = text; opens = false; gone.interval = 7000; gone.restart() }
        /// Until the app is there: a slow one, or one that gets its file over the network, takes a while.
        property bool opens: false
        function sayOpening(name) { say(qsTr("Opening “%1”…").arg(name)); opens = true; gone.interval = 30000; gone.restart() }
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 44 * Look.u }
        width: Math.min(words.implicitWidth, window.width * 0.7) + 72 * Look.u
        height: 84 * Look.u
        radius: height / 2
        color: Look.surface
        border { width: 1; color: Look.line }
        clip: true
        opacity: said !== "" || working ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.smooth } }
        // Most things are over at once, and would only flicker.
        Timer { id: slow; property bool passed: false; interval: 700; running: work.busy; onTriggered: passed = true }
        Connections { target: work; function onChanged() { if (!work.busy) slow.passed = false } }
        Rectangle {
            visible: note.said === "" && work.share >= 0
            anchors { left: parent.left; bottom: parent.bottom; leftMargin: note.radius; bottomMargin: 10 * Look.u }
            width: (note.width - 2 * note.radius) * Math.max(0, work.share); height: 6 * Look.u; radius: height / 2
            color: Look.accent
        }
        Words {
            id: words
            // It stays readable while it fades.
            property string last
            readonly property string now: note.said !== "" ? note.said : note.working ? work.text + (work.share >= 0 ? " · " + Math.floor(work.share * 100) + "%" : "") : ""
            onNowChanged: if (now) last = now
            anchors.centerIn: parent
            width: Math.min(implicitWidth, window.width * 0.7)
            text: last
            font.pixelSize: 28 * Look.u
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        Timer { id: gone; interval: 7000; onTriggered: note.said = "" }
    }
    Connections {
        target: work
        function onBinFull(items, copied) {
            if (!sheet.visible && !keyboard.visible) window.ask({ title: qsTr("Delete for good?"), text: (copied ? qsTr("The copy is done and stays. There is no room left to keep the original for a while.") : qsTr("There is no room left to keep it for a while.")) + " " + qsTr("This cannot be undone."), choices: [
                { label: qsTr("Keep"), sign: "check" },
                { label: qsTr("Delete for good"), sign: "bin", danger: true, run: () => work.removeForGood(items) }] })
        }
    }
    Connections { target: work; function onTold(text) { note.say(text) } function onDone(path) { folder.after(path); target.after(path); places.soon() } }
    Connections { target: opener; function onTold(text) { note.say(text) } function onOpening(name) { note.sayOpening(name) } }
    onActiveChanged: if (!active && note.opens) { note.opens = false; note.said = "" }
    Connections { target: network; function onCannotKeep() { note.say(qsTr("The password cannot be kept on this device. It counts until Files is closed.")) } }
    Connections { target: places; function onCannotOpen(name) { note.say(qsTr("%1 cannot be read").arg(name)) } }
}
