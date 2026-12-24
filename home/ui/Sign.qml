// One of the drawings in signs/, in any colour.
import QtQuick

Image {
    property string name
    property color colour: Look.text
    property real size: 32 * Look.u
    width: size
    height: size
    sourceSize: Qt.size(Math.ceil(size), Math.ceil(size))
    source: name ? Look.sign(name, colour) : ""
}
