// The battery, as a drawing that is as full as it is.
import QtQuick
import "../ui"

Row {
    visible: battery.works
    spacing: 5 * Look.u
    Words { text: battery.percent; anchors.verticalCenter: parent.verticalCenter; font { pixelSize: 13 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } } }
    Item {
        width: 25 * Look.u; height: 12.5 * Look.u
        anchors.verticalCenter: parent.verticalCenter
        Rectangle {
            id: hull
            width: 22.5 * Look.u; height: parent.height; radius: 4 * Look.u
            color: "transparent"
            border { width: 1.3 * Look.u; color: "#80ffffff" }
            Rectangle {
                x: 2.6 * Look.u; y: x; height: parent.height - 2 * y; radius: 2 * Look.u
                width: Math.max(2 * Look.u, (parent.width - 2 * x) * battery.percent / 100)
                color: battery.charging ? "#7ddc8b" : battery.percent <= 15 ? Look.bad : Look.text
            }
        }
        Rectangle { anchors { left: hull.right; leftMargin: 1 * Look.u; verticalCenter: parent.verticalCenter } width: 1.7 * Look.u; height: 5 * Look.u; radius: 1 * Look.u; color: "#80ffffff" }
        Sign { visible: battery.charging; anchors.centerIn: hull; name: "bolt"; size: 13 * Look.u; colour: Look.onLight }
    }
}
