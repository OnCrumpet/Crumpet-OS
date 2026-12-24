// Colours, sizes and speeds, the same as in the rest of the phone interface.
pragma Singleton
import QtQuick

QtObject {
    // One unit of a 360 wide phone. Larger screens get somewhat larger things, not much larger ones.
    property real u: 1

    readonly property color accent: "#f0a070"
    readonly property color ground: "#0b0d12"
    readonly property color surface: "#1a1f2b"
    readonly property color pressed: "#333b4f"
    readonly property color text: "#f3f4f8"
    readonly property color dim: "#aab2c3"
    readonly property color bad: "#ff9d9d"
    readonly property string font: "Inter"

    readonly property int quick: 120
    readonly property int smooth: 240
}
