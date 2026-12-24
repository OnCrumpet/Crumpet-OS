// A button with a drawing and a word.
import QtQuick
import "../ui"

Rectangle {
    id: knob
    property string sign
    property string text
    property bool chosen: false
    signal pressed
    width: inside.width + 52 * Look.u
    height: 68 * Look.u
    radius: height / 2
    color: chosen ? Look.text : "#30ffffff"
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.focused: chosen
    Row {
        id: inside
        anchors.centerIn: parent
        spacing: 14 * Look.u
        Sign { name: knob.sign; size: 32 * Look.u; colour: knob.chosen ? Look.onLight : Look.text; anchors.verticalCenter: parent.verticalCenter }
        Words { text: knob.text; color: knob.chosen ? Look.onLight : Look.text; font { pixelSize: 25 * Look.u; weight: Font.DemiBold } anchors.verticalCenter: parent.verticalCenter }
    }
    TapHandler { onTapped: knob.pressed() }
}
