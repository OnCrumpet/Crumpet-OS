// A round key. It works as the finger comes down, so that a fast PIN is not cut short.
import QtQuick

Rectangle {
    id: key
    property string label
    property string sign
    property string name: label                    // what a screen reader says
    property bool plain: false                     // without a circle, until it is pressed
    property bool strong: false
    signal pressed
    signal held

    radius: height / 2
    color: strong ? (touch.pressed ? "#ffc39c" : Look.accent) : touch.pressed ? Look.pressed : plain ? "transparent" : Look.surface
    opacity: enabled ? 1 : 0.4
    Accessible.role: Accessible.Button
    Accessible.name: name
    Accessible.onPressAction: pressed()

    Words { anchors.centerIn: parent; text: key.label; font { pixelSize: key.label.length > 1 ? 16 * Look.u : 28 * Look.u; weight: Font.Medium } }
    Image {
        anchors.centerIn: parent
        width: 26 * Look.u; height: width
        sourceSize: Qt.size(Math.ceil(width), Math.ceil(width))
        source: key.sign ? "signs/" + key.sign + ".svg" : ""
    }
    TapHandler {
        id: touch
        margin: 4 * Look.u
        longPressThreshold: 0.6
        onPressedChanged: if (pressed) key.pressed()
        onLongPressed: key.held()
    }
}
