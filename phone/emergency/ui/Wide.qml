// A button with words, and a drawing above them where there are several.
import QtQuick
import "../ui"

Rectangle {
    id: button
    property string label
    property string sign
    property bool on: false
    property color colour: Look.surface
    readonly property color ink: on ? Look.onLight : "#ffffff"
    signal pressed
    height: (sign ? 76 : 60) * Look.u
    radius: sign ? 20 * Look.u : height / 2
    color: on ? Look.accent : touch.pressed ? Qt.lighter(colour, 1.3) : colour
    border { width: Look.contrast ? 2 : 0; color: Look.line }
    opacity: enabled ? 1 : 0.4
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.checked: on
    Accessible.onPressAction: pressed()
    Column {
        anchors.centerIn: parent
        width: parent.width - 12 * Look.u
        spacing: 5 * Look.u
        Sign { anchors.horizontalCenter: parent.horizontalCenter; visible: button.sign; name: button.sign; colour: button.ink; size: 24 * Look.u }
        Words {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: button.label
            color: button.ink
            // Some languages need twice the room.
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 9 * Look.u
            font { pixelSize: (button.sign ? 14 : 20) * Look.u; weight: Font.DemiBold }
        }
    }
    TapHandler { id: touch; onTapped: button.pressed() }
}
