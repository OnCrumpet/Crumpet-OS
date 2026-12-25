// A button that can be told by its picture alone, for who does not read yet.
import QtQuick

FocusScope {
    id: button
    property string sign
    property string label
    property real size: 220 * Look.u
    property bool colours: false       // the drawing has its own
    property real room: 40 * Look.u    // that the words may take beside it
    signal pressed
    width: size
    height: size + 64 * Look.u
    Accessible.role: Accessible.Button
    Accessible.name: label
    readonly property var spoken: [label]
    Press { id: press; onPressed: button.pressed() }
    Keys.onPressed: event => press.keyDown(event)
    TapHandler { onTapped: { button.forceActiveFocus(); button.pressed() } }
    Rectangle {
        id: disc
        width: button.size; height: width; radius: width / 2
        color: button.colours ? "transparent" : button.activeFocus ? Look.text : Look.surface
        border { width: Look.contrast && !button.colours ? 2 * Look.u : 0; color: Look.line }
        scale: button.activeFocus ? 1.08 : 1
        Behavior on scale { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }
        Rectangle {
            anchors { fill: parent; margins: -9 * Look.u }
            radius: width / 2
            color: "transparent"
            border { width: 6 * Look.u; color: Look.text }
            visible: button.activeFocus
        }
        Sign { anchors.centerIn: parent; name: button.sign; size: button.colours ? button.size : button.size * 0.42; colour: button.activeFocus ? Look.onLight : Look.text }
    }
    Words {
        anchors { top: disc.bottom; topMargin: 26 * Look.u; horizontalCenter: parent.horizontalCenter }
        width: Math.min(implicitWidth, parent.width + button.room)
        text: button.label
        color: button.activeFocus ? Look.text : Look.dim
        font { pixelSize: 32 * Look.u; weight: Font.DemiBold }
    }
}
