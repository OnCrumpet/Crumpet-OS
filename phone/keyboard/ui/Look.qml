// Colours and sizes of the keyboard.
pragma Singleton
import QtQuick

QtObject {
    readonly property color ground: "#0b0d12"
    readonly property color key: "#262d3b"
    readonly property color special: "#1a1f2b"
    readonly property color pressed: "#3b455a"
    readonly property color text: "#f3f4f8"
    readonly property color dim: "#aab2c3"
    readonly property color accent: "#d9773e"
    readonly property color ink: "#0e1014"
    readonly property string font: "Inter"
    readonly property real gap: 5
    readonly property real corner: 8
}
