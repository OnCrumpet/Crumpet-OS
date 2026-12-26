// One folder: its files on the left, and on the right the one the remote is on, with what can be
// done with it. Right leads there and left back, up from the first file to the buttons above.
// With `targets` it is where something is put, and shows only folders.
import QtQuick
import Crumpet.Files
import "../photos" as Photos
import "../ui"

FocusScope {
    id: page
    signal opened(string path)
    signal leave
    signal ask(var what)
    signal type(var what)
    signal place(bool moves, var items)
    signal address
    signal password(string address)
    signal chosen

    property var goal: null
    property bool targets: false
    property bool chooses: false        // several at once
    property string zone: "list"        // or "knobs", "side"
    property int knob: 0
    property string stay: ""            // the file the remote is on: the list is made anew
    property bool fresh: true           // a folder just opened starts at its first file
    property real seat: 0
    readonly property string path: here.path
    readonly property bool isBin: path === "bin:"
    readonly property bool isNet: path.startsWith("smb:")
    readonly property bool isOverview: isNet && !here.takes && !here.trouble      // of computers, or what one shares
    readonly property var item: { here.count; stay; return here.at(list.currentIndex) }
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: device.rightToLeft ? Qt.Key_Left : Qt.Key_Right
    readonly property int backward: device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
    readonly property string spokenTitle: here.title

    Folder { id: here; onlyFolders: page.targets; onFilled: page.settle() }

    readonly property var knobs: chooses ? [
        { sign: "check", text: qsTr("Choose all"), run: () => here.chooseAll() },
        { sign: "close", text: qsTr("Done"), run: () => page.endChoosing() }
    ] : here.trouble ? [
        here.wantsPassword ? { sign: "lock", text: qsTr("Sign in"), run: () => page.password(page.path) } : { sign: "restart", text: qsTr("Try again"), run: () => here.again() }
    ] : [
        ...(targets && here.takes ? [{ sign: "check", text: goal && goal.moves ? qsTr("Move here") : qsTr("Copy here"), run: () => page.chosen() }] : []),
        ...(!targets && work.busy ? [{ sign: "close", text: qsTr("Stop"), run: () => work.stop() }] : []),
        ...(!targets && work.undo ? [{ sign: "undo", text: work.undo, run: () => work.takeBack() }] : []),
        ...(!targets && here.count && !isOverview ? [{ sign: "check", text: qsTr("Choose several"), run: () => { page.chooses = true; page.toList() } }] : []),
        ...(isBin && here.count ? [{ sign: "bin", text: qsTr("Empty it"), run: () => page.askEmpty() }] : []),
        ...(here.takes ? [{ sign: "plus", text: qsTr("New folder"), run: () => page.type({ title: qsTr("Name of the new folder"), finish: qsTr("Done"), capital: true, least: 1, done: name => work.makeFolder(page.path, name) }) }] : []),
        ...(!targets && !isBin && !isOverview ? [{ sign: "settings", text: qsTr("Order"), run: () => page.askOrder() }] : []),
        ...(isNet && path.split("/").length < 4 ? [{ sign: "keyboard", text: qsTr("Type an address"), run: () => page.address() }] : [])
    ]
    property string knobText: ""        // of the button the remote is on
    onKnobChanged: knobText = (knobs[knob] || {}).text || ""
    // They come and go. The remote never finds itself on another one than it was on, or a late
    // "Stop" would be an "Undo".
    onKnobsChanged: {
        const same = zone === "knobs" ? knobs.findIndex(one => one.text === knobText) : -1
        knob = Math.max(0, same)
        if (zone === "knobs" && same < 0 && (here.count || !knobs.length)) zone = "list"
        knobText = (knobs[knob] || {}).text || ""
    }

    /// What can be done with the one the remote is on, or with those that were chosen.
    readonly property var actions: {
        const several = chooses, one = page.item, items = several ? here.chosen : one.path ? [one.path] : []
        if (targets || !items.length || isOverview) return []
        if (isBin) return [
            { label: qsTr("Put back"), sign: "undo", about: several ? "" : one.from, run: () => { work.putBack(items); page.endChoosing(); page.toList() } },
            { label: qsTr("Delete for good"), sign: "bin", danger: true, run: () => page.askErase(items) }]
        const own = here.takes && !(!several && one.fixed)
        return [
            ...(several ? [] : [{ label: qsTr("Open"), sign: "open", run: () => page.open(one) }]),
            { label: qsTr("Copy to…"), sign: "copy", run: () => page.place(false, items) },
            ...(own && !isNet ? [{ label: qsTr("Move to…"), sign: "move", run: () => page.place(true, items) }] : []),
            ...(own && !several ? [{ label: qsTr("Rename"), sign: "keyboard", run: () => page.askName(one) }] : []),
            ...(own ? [{ label: qsTr("Delete"), sign: "bin", danger: isNet, run: () => isNet ? page.askErase(items) : (work.remove(items), page.endChoosing(), page.toList()) }] : [])]
    }

    function enter(path, stayOn) {
        endChoosing()
        stay = stayOn; fresh = true; seat = 0; knob = 0; zone = "list"
        here.open(path)
        if (activeFocus) toList()
    }
    function leaveIt() { endChoosing(); here.close() }
    function again() { here.again() }
    /// Something was done to files somewhere, and made PATH.
    function after(path) { if (!here.path) return; if (path) stay = path; here.again() }
    function toList() { zone = "list"; list.forceActiveFocus() }
    function toKnobs() { zone = "knobs"; knob = 0; list.forceActiveFocus() }
    function toSide() { if (actions.length) { zone = "side"; side.toFirst(); side.forceActiveFocus() } }
    function endChoosing() { if (!chooses) return; chooses = false; here.chooseNone(); if (zone === "side") toList() }
    function settle() {
        const same = here.indexOf(stay), was = fresh ? 0 : list.currentIndex
        fresh = false
        list.currentIndex = same >= 0 ? same : Math.max(0, Math.min(was < 0 ? 0 : was, here.count - 1))
        list.forceLayout()
        list.contentY = Math.max(list.originY, Math.min(seat, list.originY + list.contentHeight - list.height))
        list.positionViewAtIndex(list.currentIndex, ListView.Contain)
        if (here.count) stay = here.at(list.currentIndex).path
        if (zone === "side" && !actions.length) toList()
        // The remote is where something can be pressed.
        if (!here.count && zone === "list" && knobs.length && !here.looking) zone = "knobs"
        else if (here.count && zone === "knobs" && !targets && !page.pressedUp) zone = "list"
    }
    property bool pressedUp: false      // the remote went to the buttons by itself
    function open(one) { if (one.folder) opened(one.path); else if (!isBin) opener.open(one.path) }
    function step(by) {
        if (by < 0 && list.currentIndex <= 0) { if (knobs.length) { pressedUp = true; knob = 0; zone = "knobs" } return }
        list.currentIndex = Math.max(0, Math.min(here.count - 1, list.currentIndex + by))
        stay = here.at(list.currentIndex).path || ""
        seat = list.contentY
    }

    function askOrder() {
        const by = (id, text) => ({ label: text, kind: "choice", value: here.order === id, run: () => here.order = id })
        ask({ title: qsTr("Order"), choices: [by("name", qsTr("By name")), by("new", qsTr("Newest first")), by("size", qsTr("Largest first")),
            { label: qsTr("Show hidden files"), kind: "switch", value: here.hidden, run: () => here.hidden = !here.hidden }] })
    }
    function askName(one) {
        // The type stays, or no app would open it any more.
        const dot = one.folder ? -1 : one.name.lastIndexOf("."), end = dot > 0 && one.name.length - dot < 12 ? one.name.slice(dot) : ""
        type({ title: qsTr("New name"), own: true, finish: qsTr("Done"), least: 1, text: one.name.slice(0, one.name.length - end.length), done: name => { if (name + end !== one.name) work.rename(one.path, name + end) } })
    }
    function askErase(items) {
        ask({ title: qsTr("Delete for good?"), text: (items.length === 1 ? places.nameOf(items[0]) + "\n" : "") + qsTr("This cannot be undone."), choices: [
            { label: qsTr("Keep"), sign: "check" },
            { label: qsTr("Delete for good"), sign: "bin", danger: true, run: () => { if (page.isBin) work.erase(items); else work.remove(items); page.endChoosing(); page.toList() } }] })
    }
    function askEmpty() {
        const all = []
        for (let i = 0; i < here.count; i++) all.push(here.at(i).path)
        askErase(all)
    }

    Press {
        id: press
        holds: true
        onPressed: {
            if (page.zone === "knobs") { if (page.knobs[page.knob]) page.knobs[page.knob].run() }
            else if (!here.count) return
            else if (page.chooses) here.choose(list.currentIndex)
            else if (page.isBin) page.toSide()
            else page.open(page.item)
        }
        onHeld: page.toSide()
    }
    onActiveFocusChanged: if (!activeFocus) press.letGo()
    Keys.onPressed: event => {
        const key = event.key
        event.accepted = true
        if (press.isBack(key)) {
            if (event.isAutoRepeat) return
            if (zone === "side") toList()
            else if (chooses) endChoosing()
            else leave()
        } else if (zone === "side") {
            if (key === backward) toList()
            else event.accepted = false
        } else if (zone === "knobs") {
            if (key === backward) knob = Math.max(0, knob - 1)
            else if (key === forward) knob = Math.min(knobs.length - 1, knob + 1)
            else if (key === Qt.Key_Down) { if (here.count) { pressedUp = false; zone = "list" } }
            else if (key !== Qt.Key_Up) press.keyDown(event)
        }
        else if (key === Qt.Key_Up) step(-1)
        else if (key === Qt.Key_Down) step(1)
        else if (key === Qt.Key_PageUp) { if (list.currentIndex > 0) step(-Math.min(8, list.currentIndex)) }
        else if (key === Qt.Key_PageDown) step(8)
        else if (key === forward) toSide()
        else if (key === backward) return
        else { event.accepted = false; press.keyDown(event) }
    }
    Keys.onReleased: event => press.keyUp(event)

    Item {
        id: head
        anchors { left: parent.left; right: parent.right; leftMargin: Look.side; rightMargin: Look.side }
        y: 56 * Look.u
        height: 100 * Look.u
        Column {
            anchors { left: parent.left; right: buttons.left; rightMargin: 40 * Look.u; verticalCenter: parent.verticalCenter }
            Words { width: parent.width; text: here.title; font { pixelSize: 50 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
            Words {
                width: parent.width
                color: Look.dim
                font.pixelSize: 24 * Look.u
                text: page.chooses ? qsTr("%1 chosen").arg(Number(here.chosen.length).toLocaleString(Qt.locale(), "f", 0)) + (here.chosen.length && here.chosenSize ? " · " + here.chosenSize : "")
                    : here.looking ? qsTr("Looking…") : here.trouble ? "" : page.targets && here.takes ? qsTr("Choose a folder in it, or press the button at the top.") : !here.count ? "" : Number(here.count).toLocaleString(Qt.locale(), "f", 0)
            }
        }
        Row {
            id: buttons
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 16 * Look.u
            Repeater {
                model: page.knobs
                Photos.Knob {
                    required property var modelData
                    required property int index
                    sign: modelData.sign
                    text: modelData.text
                    chosen: page.zone === "knobs" && page.knob === index && list.activeFocus
                    onPressed: { page.knob = index; modelData.run() }
                }
            }
        }
    }

    ListView {
        id: list
        /// For the voice: a button above, or the file.
        readonly property var spoken: page.zone === "knobs" ? [(page.knobs[page.knob] || {}).text] : !here.count ? [notice.text]
            : [page.item.name, page.chooses && here.chosen.includes(page.item.path) ? qsTr("Chosen") : "", page.item.folder ? qsTr("Folder") : page.item.size, page.item.when]
        anchors { left: parent.left; top: head.bottom; bottom: parent.bottom; leftMargin: Look.side; topMargin: 34 * Look.u }
        width: page.targets || page.isOverview ? parent.width - 2 * Look.side : 1040 * Look.u * Math.min(1, page.width / (1920 * Look.u))
        focus: true
        clip: true
        model: here
        bottomMargin: 150 * Look.u
        spacing: 8 * Look.u
        keyNavigationEnabled: false
        highlightMoveDuration: Look.quick
        highlightMoveVelocity: -1
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: height * 0.2
        preferredHighlightEnd: height * 0.75
        reuseItems: true
        delegate: Item {
            id: line
            required property var item
            required property bool marked
            required property int index
            readonly property bool chosen: ListView.isCurrentItem && page.zone === "list" && list.activeFocus
            readonly property bool rests: ListView.isCurrentItem && page.zone === "side"
            readonly property color ink: chosen ? Look.onLight : Look.text
            width: list.width
            height: 84 * Look.u
            Accessible.role: Accessible.ListItem
            Accessible.name: item.name || ""
            Accessible.focused: chosen
            TapHandler { onTapped: { list.currentIndex = line.index; page.stay = line.item.path; page.toList(); if (page.chooses) here.choose(line.index); else page.open(line.item) } }
            Rectangle {
                anchors.fill: parent
                radius: 16 * Look.u
                color: line.chosen ? Look.text : Look.plate
                border { width: line.rests ? 3 * Look.u : Look.contrast ? 2 * Look.u : 0; color: line.rests ? Look.text : Look.line }
            }
            Sign { id: mark; anchors { left: parent.left; leftMargin: 26 * Look.u; verticalCenter: parent.verticalCenter } name: line.item.sign || ""; colour: line.item.folder && !line.chosen ? Look.accent : line.ink; size: 36 * Look.u }
            Words {
                anchors { left: mark.right; leftMargin: 24 * Look.u; right: about.left; rightMargin: 24 * Look.u; verticalCenter: parent.verticalCenter }
                text: line.item.name || ""
                color: line.ink
                // The end of a name often says more than its middle.
                elide: Text.ElideMiddle
                font { pixelSize: 29 * Look.u; weight: Font.Medium }
            }
            Words {
                id: about
                anchors { right: tick.left; rightMargin: page.chooses ? 18 * Look.u : 0; verticalCenter: parent.verticalCenter }
                text: line.item.size || ""
                color: line.chosen ? (Look.contrast ? Look.onLight : "#474e5e") : Look.dim
                font { pixelSize: 24 * Look.u; features: { "tnum": 1 } }
            }
            Rectangle {
                id: tick
                anchors { right: parent.right; rightMargin: 26 * Look.u; verticalCenter: parent.verticalCenter }
                width: page.chooses ? 38 * Look.u : 0; height: 38 * Look.u; radius: 10 * Look.u
                visible: page.chooses
                color: line.marked ? Look.deepAccent : "transparent"
                border { width: 3 * Look.u; color: line.marked ? Look.deepAccent : line.chosen ? "#474e5e" : Look.dim }
                Sign { visible: line.marked; anchors.centerIn: parent; name: "check"; size: 28 * Look.u; colour: "#ffffff" }
            }
        }
    }

    Column {
        anchors { verticalCenter: parent.verticalCenter; horizontalCenter: parent.horizontalCenter }
        width: 1000 * Look.u
        spacing: 26 * Look.u
        visible: !here.count && !here.looking
        Sign { anchors.horizontalCenter: parent.horizontalCenter; name: here.trouble ? "warning" : page.isBin ? "bin" : "folder"; size: 120 * Look.u; colour: Look.dim }
        Words {
            id: notice
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: here.wantsPassword ? qsTr("A name and a password are needed here.") : here.trouble ? here.trouble : page.isOverview ? qsTr("Nothing was found on the home network")
                : page.targets ? qsTr("No folders in here") : page.isBin ? qsTr("Nothing was deleted") : qsTr("This folder is empty")
            font { pixelSize: 40 * Look.u; weight: Font.DemiBold }
        }
        Words {
            width: parent.width
            visible: text !== ""
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: Look.dim
            font.pixelSize: 28 * Look.u
            text: here.trouble || page.targets ? "" : page.isOverview ? qsTr("Folders have to be shared on the computer or network drive first. Some only show up when their address is typed.")
                : page.isBin || page.isNet || !device.phoneApp ? "" : qsTr("To send files here from a phone, open “%1” on the home screen.").arg(device.phoneApp)
        }
    }

    // The one the remote is on.
    Column {
        id: aside
        visible: !page.targets && !page.isOverview && here.count > 0
        anchors { left: list.right; leftMargin: 56 * Look.u; right: parent.right; rightMargin: Look.side; top: list.top }
        spacing: 22 * Look.u
        Item {
            width: parent.width
            height: page.chooses ? 150 * Look.u : 300 * Look.u / Math.max(1, device.size)
            Photos.Picture {
                id: preview
                anchors.fill: parent
                visible: path !== ""
                // Not each one that is only passed.
                Timer { id: rest; interval: 250; onTriggered: preview.path = page.item.picture ? page.item.path : "" }
                Connections { target: page; function onItemChanged() { const next = page.item.picture ? page.item.path : ""; if (next !== preview.path) { preview.path = ""; rest.restart() } } }
                video: !!page.item.video
            }
            Rectangle {
                visible: !preview.visible
                anchors.fill: parent
                radius: 12 * Look.u
                color: Look.surface
                border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                Sign { anchors.centerIn: parent; name: page.chooses ? "check" : page.item.sign || ""; size: 90 * Look.u; colour: Look.dim }
            }
        }
        Column {
            width: parent.width
            spacing: 6 * Look.u
            visible: !page.chooses
            Words { width: parent.width; text: page.item.name || ""; wrapMode: Text.Wrap; maximumLineCount: 2; font { pixelSize: 28 * Look.u; weight: Font.DemiBold } }
            Words { width: parent.width; color: Look.dim; font.pixelSize: 24 * Look.u; text: [page.item.size, page.item.when].filter(text => text).join(" · ") }
        }
        Lines {
            id: side
            width: parent.width
            height: Math.min(contentHeight, page.height - aside.y - y - 40 * Look.u)
            lineHeight: 72 * Look.u
            list: page.actions
            onBack: page.toList()
        }
    }
    Words {
        visible: page.chooses && !here.chosen.length
        anchors { left: aside.left; right: aside.right; top: aside.bottom }
        wrapMode: Text.Wrap
        color: Look.dim
        text: qsTr("OK marks a file. Then press right.")
    }
}
