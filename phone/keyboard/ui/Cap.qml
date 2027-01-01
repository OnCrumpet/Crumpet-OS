// One key.
import QtQuick

Item {
    id: cap
    required property var modelData
    required property int index
    readonly property string kind: modelData.kind
    readonly property bool down: keyboard.pressed.indexOf(index) >= 0
    readonly property bool accented: kind === "enter" || (kind === "shift" && keyboard.locked)
    readonly property bool emoji: keyboard.emoji && kind === "letter"
    readonly property string sign: kind === "enter" ? keyboard.enter : kind === "shift" && keyboard.locked ? "locked"
        : ["shift", "delete", "globe", "hide", "emoji"].includes(kind) ? kind : kind === "group" ? modelData.lower : ""
    x: modelData.x; y: modelData.y
    width: modelData.wide; height: modelData.high
    visible: kind !== "gap"

    Rectangle {
        anchors { fill: parent; margins: Look.gap / 2 }
        radius: Look.corner
        color: cap.accented ? (cap.down ? Qt.lighter(Look.accent, 1.2) : Look.accent)
            : cap.down ? Look.pressed : cap.emoji ? "transparent"
            : cap.kind === "group" ? (keyboard.group === cap.modelData.page ? Look.key : "transparent") : cap.kind === "letter" || cap.kind === "space" ? Look.key : Look.special
    }
    Text {
        anchors.centerIn: parent
        visible: !cap.sign
        text: cap.kind === "space" && keyboard.sliding ? "◂  ▸" : keyboard.upper ? cap.modelData.upper : cap.modelData.lower
        color: cap.kind === "space" ? Look.dim : Look.text
        font { family: Look.font; pixelSize: cap.emoji ? 28 : cap.kind === "letter" ? 22 : 14; weight: cap.kind === "letter" ? Font.Normal : Font.Medium }
    }
    Sign {
        anchors.centerIn: parent
        visible: cap.sign
        name: cap.sign
        filled: cap.kind === "shift" && keyboard.upper
        scale: cap.kind === "group" ? 0.85 : 1
        colour: cap.accented ? Look.ink : cap.kind === "group" && keyboard.group !== cap.modelData.page ? Look.dim : Look.text
    }
}
