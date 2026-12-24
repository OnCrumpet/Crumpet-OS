import QtQuick

FocusScope {
    id: page
    signal wanted(string what)
    signal options(var app, bool isWindow, string group)
    property string moving: ""

    readonly property var groups: [
        { name: "home", title: "", list: apps.home },
        { name: "open", title: qsTr("Open now"), list: windows.open },
        { name: "others", title: qsTr("More apps"), list: apps.others },
        { name: "tools", title: qsTr("System tools"), list: device.showTools ? apps.tools : [] }
    ]
    readonly property var shown: groups.filter(group => group.list.length > 0)
    property string at: "home"                     // the row, or "bar"
    property string lastRow: "home"
    readonly property int row: Math.max(0, shown.findIndex(group => group.name === lastRow))
    readonly property var item: rows.count ? rowOf(shown[row] ? shown[row].name : "home") : null
    readonly property var app: item ? item.chosen : null
    readonly property color light: app && app.colour ? app.colour : Look.surface
    // The app one came from, for the way back.
    readonly property var last: windows.open.length ? windows.open[0] : null

    function rowOf(name) {
        for (let i = 0; i < rows.count; i++)
            if (rows.itemAt(i) && rows.itemAt(i).name === name) return rows.itemAt(i)
        return null
    }
    function go(name) {
        at = name
        if (name === "bar") { bar.forceActiveFocus(); return }
        lastRow = name
        const next = rowOf(name)
        if (next) next.forceActiveFocus()
    }
    function toStart() {
        moving = ""
        const first = rowOf("home")
        if (first && apps.home.length) first.goTo(apps.home[0].id)
        go(shown.length ? shown[0].name : "bar")
    }
    function step(by) {
        const next = row + by
        if (at === "bar") { if (by > 0 && shown.length) go(shown[row].name) }
        else if (next < 0) go("bar")
        else if (next < shown.length) go(shown[next].name)
    }
    // A row that was on may be gone: the last open app closed.
    function mend() { if (activeFocus && at !== "bar" && shown.length && !shown.some(g => g.name === at)) go(shown[Math.min(row, shown.length - 1)].name) }
    onShownChanged: Qt.callLater(mend)
    onActiveFocusChanged: Qt.callLater(mend)

    Keys.onPressed: event => {
        if (moving) {
            if (event.key === Qt.Key_Left) apps.move(moving, -1)
            else if (event.key === Qt.Key_Right) apps.move(moving, 1)
            else if (press.isBack(event.key)) moving = ""
            event.accepted = true
        } else if (event.key === Qt.Key_Down) { step(1); event.accepted = true }
        else if (event.key === Qt.Key_Up) { step(-1); event.accepted = true }
        else if (press.isBack(event.key) && !event.isAutoRepeat) {
            if (at === "home" && last) windows.goTo(last.window)
            else toStart()
            event.accepted = true
        }
    }
    Press { id: press }

    // What the remote is on, in large.
    Column {
        id: hero
        x: Look.side
        y: 212 * Look.u
        width: parent.width * 0.7
        spacing: 14 * Look.u
        opacity: page.at === "bar" ? 0.35 : 1
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
        Words {
            width: parent.width
            text: page.app ? page.app.name : ""
            font { pixelSize: 76 * Look.u; weight: Font.Bold; letterSpacing: -1.5 * Look.u }
        }
        Words {
            width: parent.width
            visible: text !== ""
            text: !page.app ? "" : page.lastRow === "open" && page.app.title && page.app.title !== page.app.name ? page.app.title : page.app.about || ""
            color: Look.dim
            font.pixelSize: 30 * Look.u
            wrapMode: Text.Wrap
            maximumLineCount: 2
        }
        // What the keys do here. Said small, and only what is not obvious.
        Row {
            topPadding: 12 * Look.u
            spacing: 36 * Look.u
            component Hint: Row {
                property string key
                property string does
                spacing: 12 * Look.u
                Rectangle {
                    width: name.width + 24 * Look.u; height: 36 * Look.u; radius: height / 2; color: "#24ffffff"
                    anchors.verticalCenter: parent.verticalCenter
                    Words { id: name; anchors.centerIn: parent; text: parent.parent.key; font { pixelSize: 20 * Look.u; weight: Font.DemiBold } }
                }
                Words { text: parent.does; color: Look.dim; font.pixelSize: 22 * Look.u; anchors.verticalCenter: parent.verticalCenter }
            }
            Hint { visible: page.moving !== ""; key: "◀ ▶"; does: qsTr("move it") }
            Hint { visible: page.moving !== ""; key: qsTr("OK"); does: qsTr("leave it here") }
            Hint { visible: !page.moving; key: qsTr("Hold OK"); does: qsTr("more choices") }
            Hint { visible: !page.moving && page.last !== null && page.at === "home"; key: qsTr("Back"); does: page.last ? qsTr("return to %1").arg(page.last.name) : "" }
            Hint { visible: !page.moving; key: qsTr("Hold Home"); does: qsTr("quick menu, in any app") }
        }
    }

    Item {
        id: field
        // The row the remote is on is always at the same height; those above it are gone.
        property real gone: page.item ? page.item.y : 0
        Behavior on gone { NumberAnimation { duration: Look.smooth; easing.type: Easing.OutCubic } }
        y: 548 * Look.u - gone
        width: parent.width
        Column {
            width: parent.width
            Repeater {
                id: rows
                model: page.groups.length
                AppRow {
                    id: line
                    required property int index
                    readonly property var group: page.groups[index]
                    readonly property string name: group.name
                    title: group.title
                    list: group.list
                    window: name === "open"
                    moving: name === "home" ? page.moving : ""
                    visible: list.length > 0
                    opacity: page.item && y < page.item.y ? 0 : page.at === name ? 1 : 0.62
                    Behavior on opacity { NumberAnimation { duration: Look.smooth } }
                    onActiveFocusChanged: if (activeFocus) { page.at = name; page.lastRow = name }
                    onOpened: app => {
                        if (page.moving) { page.moving = ""; return }
                        const open = app.window || windows.windowOf(app.id)
                        if (open) windows.goTo(open)
                        else apps.start(app.id)
                    }
                    onMore: app => page.options(app, name === "open", name)
                }
            }
        }
    }

    TopBar {
        id: bar
        y: 48 * Look.u
        width: parent.width
        onWanted: what => page.wanted(what)
        onActiveFocusChanged: if (activeFocus) page.at = "bar"
    }
    Component.onCompleted: toStart()
}
