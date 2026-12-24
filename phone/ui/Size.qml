// The unit of the phone's pages: a phone is 390 of them wide, whatever it is. The TV's Look has
// the colours and the unit; here it only learns how large the screen is.
import QtQuick
import "../ui"

Binding {
    property real wide: 390
    target: Look
    property: "lines"
    value: wide / 390 * 1080
}
