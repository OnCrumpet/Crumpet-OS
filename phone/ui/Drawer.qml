// All apps, by name, with a field to find one. It comes up under the finger.
import QtQuick
import "../ui"

Rectangle {
    id: drawer
    signal opened(var app)
    signal more(var app)
    property real openness: 0
    property bool held: false
    y: (1 - openness) * height
    visible: openness > 0
    color: "#f20b0d12"
    radius: 24 * Look.u * (openness < 1 ? 1 : 0)
    Behavior on openness { enabled: !drawer.held; NumberAnimation { duration: Look.smooth; easing.type: Easing.OutCubic } }

    function pull(way) { held = true; openness = Math.max(0, Math.min(1, way / (height * 0.7))) }
    function settle(way, speed) { held = false; openness = speed > 300 || (openness > 0.4 && speed > -300) ? 1 : 0 }
    function show() { held = false; openness = 1 }
    function hide() { held = false; openness = 0; stopTyping() }
    function type() { word.forceActiveFocus() }
    function stopTyping() { if (word.focus) { word.focus = false; Qt.inputMethod.hide() } }
    onOpennessChanged: if (openness === 0) { word.text = ""; stopTyping(); list.positionViewAtBeginning() }

    readonly property var all: [...apps.home, ...apps.others, ...apps.tools].sort((a, b) => a.name.localeCompare(b.name))
    readonly property var found: {
        const wanted = word.text.trim().toLowerCase()
        if (!wanted) return all
        // What begins with it goes first, then what has it anywhere.
        const rank = app => { const name = app.name.toLowerCase(); return name.startsWith(wanted) ? 0 : name.split(/[\s-]+/).some(w => w.startsWith(wanted)) ? 1 : name.includes(wanted) || (wanted.length > 2 && (app.about || "").toLowerCase().includes(wanted)) ? 2 : 9 }
        return all.map(a => [rank(a), a]).filter(x => x[0] < 9).sort((x, y) => x[0] - y[0]).map(x => x[1])
    }
    readonly property int across: width > height ? 7 : 4

    MouseArea { anchors.fill: parent }  // nothing under it is touched
    Rectangle {
        id: field
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 * Look.u; topMargin: 14 * Look.u }
        height: 48 * Look.u
        radius: height / 2
        color: Look.surface
        border { width: word.activeFocus ? 2 : 1; color: word.activeFocus ? Look.accent : Look.line }
        Sign { id: glass; anchors { verticalCenter: parent.verticalCenter; left: parent.left; leftMargin: 16 * Look.u } name: "search"; size: 20 * Look.u; colour: Look.dim }
        TextInput {
            id: word
            anchors { left: glass.right; right: clear.left; leftMargin: 12 * Look.u; rightMargin: 12 * Look.u; top: parent.top; bottom: parent.bottom }
            verticalAlignment: TextInput.AlignVCenter
            clip: true
            color: Look.text
            selectionColor: Look.deepAccent
            font { family: Look.font; pixelSize: 16 * Look.u }
            inputMethodHints: Qt.ImhNoAutoUppercase
            Accessible.name: qsTr("Search apps")
            onAccepted: if (drawer.found.length) { drawer.opened(drawer.found[0]); drawer.hide() }
            Words { visible: !word.text; anchors { left: parent.left; verticalCenter: parent.verticalCenter } text: qsTr("Search apps"); color: Look.dim; font.pixelSize: 16 * Look.u }
        }
        Sign {
            id: clear
            anchors { verticalCenter: parent.verticalCenter; right: parent.right; rightMargin: 16 * Look.u }
            name: "close"; size: 20 * Look.u; colour: Look.dim; opacity: word.text ? 1 : 0
            TapHandler { margin: 14 * Look.u; onTapped: word.text = "" }
        }
    }
    GridView {
        id: list
        anchors { left: parent.left; right: parent.right; margins: 16 * Look.u; top: field.bottom; topMargin: 16 * Look.u; bottom: parent.bottom }
        clip: true
        cellWidth: width / drawer.across
        cellHeight: 104 * Look.u
        model: drawer.found
        // Pulled down past its beginning, the whole page goes.
        onContentYChanged: if (dragging && contentY < originY - 70 * Look.u) far = true
        onDragEnded: { if (far) drawer.hide(); far = false }
        property bool far: false
        delegate: Icon {
            required property var modelData
            app: modelData
            width: list.cellWidth
            onOpened: { drawer.opened(app); drawer.hide() }
            onMore: drawer.more(app)
        }
        Words { visible: !drawer.found.length; anchors.horizontalCenter: parent.horizontalCenter; y: 40 * Look.u; text: qsTr("No app is called that"); color: Look.dim; font.pixelSize: 16 * Look.u }
    }
}
