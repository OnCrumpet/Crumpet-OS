// The code of a backup, in five groups of four, as on a bank card.
import QtQuick
import "../ui"

Row {
    id: code
    property string digits
    property bool empty: false         // shows where digits are still missing
    property real size: 52 * Look.u
    spacing: size * 0.62
    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: true
    Accessible.role: Accessible.StaticText
    Accessible.name: digits.replace(/(....)/g, "$1 ")
    Repeater {
        model: 5
        Row {
            id: group
            required property int index
            spacing: code.size * 0.1
            Repeater {
                model: 4
                Item {
                    required property int index
                    readonly property string digit: code.digits[group.index * 4 + index] || ""
                    width: code.size * 0.68; height: code.size * 1.3
                    Words { anchors.centerIn: parent; text: parent.digit; font { pixelSize: code.size; weight: Font.DemiBold; features: { "tnum": 1 } } }
                    Rectangle { visible: code.empty && !parent.digit; anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter } width: parent.width * 0.8; height: 4 * Look.u; radius: height / 2; color: "#6b7386" }
                }
            }
        }
    }
}
