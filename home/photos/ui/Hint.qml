// What the keys do in a picture that was made larger, for a few seconds.
import QtQuick
import "../ui"

Rectangle {
    id: hint
    property real zoom: 1
    property bool covered: false        // by the buttons
    onZoomChanged: { visible = zoom > 1; gone.restart() }
    visible: false
    opacity: covered ? 0 : 1
    anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 60 * Look.u }
    width: says.implicitWidth + 80 * Look.u; height: 84 * Look.u; radius: height / 2
    color: "#d9000000"
    Words {
        id: says
        anchors.centerIn: parent
        text: [qsTr("Arrows: move"), hint.zoom < 4 ? qsTr("OK: larger") : "", qsTr("Back: normal size")].filter(one => one).join("   ·   ")
        font.pixelSize: 30 * Look.u
    }
    Timer { id: gone; interval: 6000; onTriggered: hint.visible = false }
}
