// A round button with a drawing in it.
import QtQuick
import "../ui"

Rectangle {
    id: button
    property string sign
    property string label              // what it is called when read aloud
    signal pressed
    width: 44 * Look.u
    height: width
    radius: width / 2
    color: touch.pressed ? "#24ffffff" : "transparent"
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: pressed()
    Sign { anchors.centerIn: parent; name: button.sign; size: 24 * Look.u }
    TapHandler { id: touch; onTapped: button.pressed() }
}
