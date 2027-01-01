// A round key. It works as the finger comes down, like those of the lock screen.
import QtQuick
import "../ui"

Rectangle {
    id: key
    property string label
    property string sign
    property string name: label                    // what a screen reader says
    property bool plain: false
    signal pressed
    height: width
    radius: width / 2
    color: touch.pressed ? "#333b4f" : plain ? "transparent" : Look.surface
    border { width: Look.contrast && !plain ? 2 : 0; color: Look.line }
    Accessible.role: Accessible.Button
    Accessible.name: name
    Accessible.onPressAction: pressed()
    Words { anchors.centerIn: parent; visible: !key.sign; text: key.label; font { pixelSize: 28 * Look.u; weight: Font.Medium } }
    Sign { anchors.centerIn: parent; visible: key.sign; name: key.sign; size: 26 * Look.u }
    TapHandler { id: touch; margin: 4 * Look.u; onPressedChanged: if (pressed) key.pressed() }
}
