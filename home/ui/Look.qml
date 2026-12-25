// Colours, sizes and speeds. Change this file first if you want another look: a copy of it in
// ~/.local/share/crumpet-home/ui takes the place of this one.
pragma Singleton
import QtQuick

QtObject {
    // Every size is given for a 1080 lines high screen and grows with it.
    property real lines: 1080
    readonly property real u: lines / 1080 * device.size

    // What stands out: a light one that can be read on the dark ground, and a deep one that white
    // can be read on. Add your own here, and its name to `colours` in SettingsPage.qml.
    readonly property var colours: ({
        orange: ["#f0a070", "#d9773e"],             // Crumpet OS's own
        gold: ["#eec25a", "#a87a10"],
        green: ["#7fd39a", "#2f8a50"],
        blue: ["#7fbdf5", "#2f74c0"],
        violet: ["#b9a2f7", "#7a56d0"],
        pink: ["#f59ac0", "#c9447e"]
    })
    // The setup and the phone have no such setting.
    readonly property var colour: colours[device.colour] || colours.orange
    readonly property color accent: colour[0]
    readonly property color deepAccent: colour[1]
    readonly property color ground: contrast ? "#000000" : "#0b0d12"
    // The setup and the phone have no such setting.
    readonly property bool contrast: device.contrast === true
    readonly property color surface: contrast ? "#000000" : "#1a1f2b"
    readonly property color line: contrast ? "#c8ffffff" : "#1fffffff"
    readonly property color plate: contrast ? "#000000" : "#0fffffff"   // under a line that can be chosen
    readonly property color panel: contrast ? "#000000" : "#151a26"
    readonly property color text: contrast ? "#ffffff" : "#f3f4f8"
    readonly property color dim: contrast ? "#ffffff" : "#aab2c3"
    readonly property color onLight: "#0e1014"
    readonly property color bad: "#ff9d9d"
    readonly property string font: "Inter"

    readonly property real side: 96 * u            // TVs may cut off the edge of the picture
    readonly property real corner: 18 * u

    readonly property int quick: device.calm ? 0 : 130
    readonly property int smooth: device.calm ? 0 : 200
    readonly property int slow: device.calm ? 0 : 520

    /// A small sound for what the person did. Never over an app, or while something plays.
    function click(name) { if (device.clicks === true && windows.atHome && !playing.plays) clicks.play(name) }
    function icon(name) { return "image://app/" + encodeURIComponent(name || "application-x-executable") }
    function sign(name, colour) { return "image://sign/" + name + "/" + Qt.color(colour).toString().slice(-6) }
}
