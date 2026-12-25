// The home screen of a child: the apps a grown-up chose, as large pictures, and nothing else.
import QtQuick

FocusScope {
    id: page
    signal other                       // somebody else wants to watch
    signal power
    signal wantsApp
    readonly property var child: family.child || ({})
    readonly property var list: [...apps.allowed, { id: "", name: qsTr("Another app"), sign: "plus" }]
    property color light: Look.surface
    readonly property string spokenTitle: child.name || ""
    readonly property int columns: Math.max(2, Math.floor((width - 2 * Look.side + 48 * Look.u) / (420 * Look.u)))

    function toStart() { grid.currentIndex = 0; grid.positionViewAtBeginning(); grid.forceActiveFocus() }

    Row {
        id: head
        anchors { left: parent.left; leftMargin: Look.side }
        y: 56 * Look.u
        spacing: 28 * Look.u
        Sign { name: page.child.picture ? "face-" + page.child.picture : ""; size: 120 * Look.u }
        Words { anchors.verticalCenter: parent.verticalCenter; text: page.child.name || ""; font { pixelSize: 60 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
    }
    Row {
        anchors { right: buttons.left; rightMargin: 56 * Look.u; verticalCenter: head.verticalCenter }
        spacing: 22 * Look.u
        visible: page.child.left !== null && page.child.left !== undefined
        TimeLeft { seconds: page.child.left === undefined ? null : page.child.left; anchors.verticalCenter: parent.verticalCenter }
        Words { anchors.verticalCenter: parent.verticalCenter; text: Child.lasts(page.child.left); font { pixelSize: 36 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } } }
    }
    Row {
        id: buttons
        anchors { right: parent.right; rightMargin: Look.side; verticalCenter: head.verticalCenter }
        spacing: 24 * Look.u
        component Round: Rectangle {
            id: round
            property string sign
            property string label
            signal pressed
            width: 84 * Look.u; height: width; radius: width / 2
            color: activeFocus ? Look.text : Look.contrast ? Look.panel : "#1cffffff"
            border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
            Accessible.role: Accessible.Button
            Accessible.name: label
            readonly property var spoken: [label]
            Press { id: press; onPressed: round.pressed() }
            Keys.onPressed: event => press.keyDown(event)
            Keys.onDownPressed: grid.forceActiveFocus()
            TapHandler { onTapped: round.pressed() }
            Sign { anchors.centerIn: parent; name: round.sign; size: 42 * Look.u; colour: round.activeFocus ? Look.onLight : Look.text }
            Words { visible: round.activeFocus; anchors { top: parent.bottom; topMargin: 10 * Look.u; right: parent.right } text: round.label; font { pixelSize: 24 * Look.u; weight: Font.DemiBold } }
        }
        Round { id: others; sign: "people"; label: qsTr("Somebody else"); onPressed: page.other(); Keys.onRightPressed: if (!place.rightToLeft) off.forceActiveFocus(); Keys.onLeftPressed: if (place.rightToLeft) off.forceActiveFocus() }
        Round { id: off; sign: "power"; label: qsTr("Power"); onPressed: page.power(); Keys.onLeftPressed: if (!place.rightToLeft) others.forceActiveFocus(); Keys.onRightPressed: if (place.rightToLeft) others.forceActiveFocus() }
    }

    Words {
        visible: !apps.allowed.length
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 200 * Look.u }
        text: qsTr("There is nothing here yet. A grown-up can press the plus.")
        color: Look.dim
        font.pixelSize: 34 * Look.u
    }
    GridView {
        id: grid
        focus: true
        anchors { left: parent.left; leftMargin: Look.side - 24 * Look.u; top: head.bottom; topMargin: 56 * Look.u; bottom: parent.bottom }
        width: page.columns * cellWidth
        cellWidth: Math.floor((page.width - 2 * Look.side + 48 * Look.u) / page.columns)
        cellHeight: 400 * Look.u
        bottomMargin: 40 * Look.u
        clip: true
        model: page.list
        highlightMoveDuration: Look.smooth
        // The list is made anew when an app comes or goes.
        property string stay: ""
        onModelChanged: currentIndex = Math.max(0, page.list.findIndex(app => app.id === stay))
        onCurrentIndexChanged: if (activeFocus && page.list[currentIndex]) stay = page.list[currentIndex].id
        Keys.onPressed: event => {
            if (apps.starting.id) { if (press.isBack(event.key) && !event.isAutoRepeat) apps.leave(); event.accepted = true }
            else if (event.key === Qt.Key_Up && currentIndex < page.columns) { others.forceActiveFocus(); event.accepted = true }
            else if (event.key === Qt.Key_Down && currentIndex + page.columns >= count && Math.floor(currentIndex / page.columns) < Math.floor((count - 1) / page.columns)) {
                currentIndex = count - 1  // the last row may be shorter
                event.accepted = true
            } else if (press.isBack(event.key)) { if (!event.isAutoRepeat && windows.open.length) windows.goTo(windows.open[0].window); event.accepted = true }
        }
        Press { id: press }
        delegate: Item {
            id: cell
            required property var modelData
            required property int index
            readonly property bool chosen: GridView.isCurrentItem && grid.activeFocus
            readonly property bool open: modelData.id !== "" && windows.open.length > 0 && windows.windowOf(modelData.id) !== ""
            focus: GridView.isCurrentItem
            width: grid.cellWidth; height: grid.cellHeight
            z: chosen ? 1 : 0
            Accessible.role: Accessible.Button
            Accessible.name: modelData.name
            readonly property var spoken: [modelData.name]
            function go() {
                grid.currentIndex = index
                if (!modelData.id) { page.wantsApp(); return }
                const there = windows.windowOf(modelData.id)
                if (there) windows.goTo(there); else apps.start(modelData.id)
            }
            Press { id: pressed; onPressed: cell.go() }
            Keys.onPressed: event => pressed.keyDown(event)
            TapHandler { onTapped: cell.go() }
            Rectangle {
                id: tile
                x: 24 * Look.u; y: 32 * Look.u  // room for the ring
                width: parent.width - 48 * Look.u; height: 290 * Look.u
                radius: 40 * Look.u
                readonly property color base: cell.modelData.colour || Look.surface
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.lighter(tile.base, 1.45) }
                    GradientStop { position: 1; color: tile.base }
                }
                border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                scale: cell.chosen ? 1.05 : 1
                Behavior on scale { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }
                Rectangle {
                    anchors { fill: parent; margins: -10 * Look.u }
                    radius: parent.radius + 10 * Look.u
                    color: "transparent"
                    border { width: 7 * Look.u; color: Look.text }
                    visible: cell.chosen
                }
                Image {
                    visible: !cell.modelData.sign
                    anchors.centerIn: parent
                    width: 170 * Look.u; height: width
                    sourceSize: Qt.size(Math.ceil(width), Math.ceil(width))
                    source: cell.modelData.icon ? Look.icon(cell.modelData.icon) : ""
                    asynchronous: true
                }
                Sign { visible: !!cell.modelData.sign; anchors.centerIn: parent; name: cell.modelData.sign || ""; size: 110 * Look.u; colour: Look.dim }
                Rectangle {
                    visible: cell.open
                    anchors { right: parent.right; top: parent.top; margins: 26 * Look.u }
                    width: 24 * Look.u; height: width; radius: width / 2; color: Look.accent
                    border { width: 3 * Look.u; color: Look.onLight }
                }
            }
            Words {
                anchors { top: tile.bottom; topMargin: 22 * Look.u; horizontalCenter: parent.horizontalCenter }
                width: Math.min(implicitWidth, tile.width)
                text: cell.modelData.name
                color: cell.chosen ? Look.text : Look.dim
                font { pixelSize: 34 * Look.u; weight: Font.DemiBold }
            }
        }
    }
}
