// Colours, sizes and speeds. Change this file first if you want another look: a copy of it in
// ~/.local/share/crumpet-home/ui takes the place of this one.
pragma Singleton
import QtQuick

QtObject {
    // Every size is given for a 1080 lines high screen and grows with it.
    property real lines: 1080
    readonly property real u: lines / 1080 * device.size

    readonly property color accent: "#f0a070"      // Crumpet OS's own warm orange, light enough to read
    readonly property color deepAccent: "#d9773e"
    readonly property color ground: "#0b0d12"
    readonly property color surface: "#1a1f2b"
    readonly property color line: "#1fffffff"
    readonly property color text: "#f3f4f8"
    readonly property color dim: "#aab2c3"
    readonly property color onLight: "#0e1014"
    readonly property color bad: "#ff9d9d"
    readonly property string font: "Inter"

    readonly property real side: 96 * u            // TVs may cut off the edge of the picture
    readonly property real corner: 18 * u

    readonly property int quick: device.calm ? 0 : 130
    readonly property int smooth: device.calm ? 0 : 260
    readonly property int slow: device.calm ? 0 : 520

    function icon(name) { return "image://app/" + encodeURIComponent(name || "application-x-executable") }
    function sign(name, colour) { return "image://sign/" + name + "/" + Qt.color(colour).toString().slice(-6) }
}
