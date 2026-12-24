// A round button with a drawing and a word.
import QtQuick
import "../ui"

Rectangle {
    id: pill
    property string sign
    property string text
    property string more               // said after it, quieter
    property bool chosen: false        // the remote is on it
    property bool used: false          // it is the one that is shown
    signal pressed
    width: inside.width + 48 * Look.u
    height: 72 * Look.u
    radius: height / 2
    color: chosen ? Look.text : used ? Look.deepAccent : Look.contrast ? Look.panel : "#14ffffff"
    border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
    Behavior on color { ColorAnimation { duration: Look.quick } }
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.focused: chosen
    TapHandler { onTapped: pill.pressed() }
    Row {
        id: inside
        anchors.centerIn: parent
        spacing: 14 * Look.u
        Sign { visible: pill.sign !== ""; name: pill.sign; size: 34 * Look.u; colour: pill.chosen ? Look.onLight : Look.text; anchors.verticalCenter: parent.verticalCenter }
        Words { visible: text !== ""; text: pill.text; color: pill.chosen ? Look.onLight : Look.text; font { pixelSize: 28 * Look.u; weight: Font.DemiBold } anchors.verticalCenter: parent.verticalCenter }
        Words { visible: text !== ""; text: pill.more; color: pill.chosen ? (Look.contrast ? Look.onLight : "#474e5e") : Look.contrast || pill.used ? Look.text : Look.dim; font { pixelSize: 26 * Look.u; features: { "tnum": 1 } } anchors.verticalCenter: parent.verticalCenter }
    }
}
