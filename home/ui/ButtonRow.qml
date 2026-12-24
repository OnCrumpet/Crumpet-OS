// A few big buttons side by side: { sign, label, colours, run }.
import QtQuick

FocusScope {
    id: row
    property var list: []
    property real size: 220 * Look.u
    property int at: 0
    property real gap: Math.min(80 * Look.u, size * 0.36)
    signal up
    width: inside.width
    height: size + 64 * Look.u
    function toFirst() { at = 0 }
    onListChanged: at = Math.max(0, Math.min(at, list.length - 1))
    Keys.onPressed: event => {
        const by = event.key === Qt.Key_Left ? -1 : event.key === Qt.Key_Right ? 1 : 0
        if (by) { at = Math.max(0, Math.min(list.length - 1, at + (place.rightToLeft ? -by : by))); event.accepted = true }
        else if (event.key === Qt.Key_Up) { up(); event.accepted = true }
    }
    Row {
        id: inside
        spacing: row.gap
        Repeater {
            model: row.list
            BigButton {
                required property var modelData
                required property int index
                size: row.size
                room: row.gap
                sign: modelData.sign
                label: modelData.label
                colours: !!modelData.colours
                focus: row.at === index
                onPressed: { row.at = index; modelData.run() }
            }
        }
    }
}
