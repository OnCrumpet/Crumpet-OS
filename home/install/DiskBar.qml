// What a disk holds, as a bar: one piece for each thing, as wide as it is large, and what it is written under it.
// pieces: [{ name, size, colour, kind }] with kind "free" for room that belongs to nothing.
import QtQuick
import "../ui"

Column {
    id: bar
    property string title
    property var pieces: []
    readonly property real total: pieces.reduce((sum, one) => sum + one.size, 0) || 1
    spacing: 14 * Look.u
    Words { width: parent.width; text: bar.title; color: Look.dim; font { pixelSize: 24 * Look.u; weight: Font.DemiBold } }
    Row {
        id: row
        width: parent.width
        spacing: 4 * Look.u
        // One that is too thin to see still is there.
        readonly property real least: 14 * Look.u
        readonly property real room: width - spacing * (bar.pieces.length - 1) - least * bar.pieces.length
        Repeater {
            model: bar.pieces
            Rectangle {
                required property var modelData
                width: row.least + row.room * modelData.size / bar.total
                height: 46 * Look.u
                radius: 10 * Look.u
                color: modelData.kind === "free" ? "transparent" : modelData.colour
                border { width: modelData.kind === "free" || Look.contrast ? 2 * Look.u : 0; color: Look.dim }
            }
        }
    }
    Flow {
        width: parent.width
        spacing: 26 * Look.u
        Repeater {
            model: bar.pieces
            Row {
                id: named
                required property var modelData
                spacing: 10 * Look.u
                Rectangle {
                    width: 18 * Look.u; height: width; radius: width / 3
                    anchors.verticalCenter: parent.verticalCenter
                    color: named.modelData.kind === "free" ? "transparent" : named.modelData.colour
                    border { width: named.modelData.kind === "free" || Look.contrast ? 2 * Look.u : 0; color: Look.dim }
                }
                Words { text: named.modelData.name; font.pixelSize: 24 * Look.u }
            }
        }
    }
}
