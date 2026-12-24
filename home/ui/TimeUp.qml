// A child's time is over, or it is too early or too late. Says why and until when.
import QtQuick

FocusScope {
    id: page
    signal more
    signal other
    signal power
    readonly property var child: family.child || ({})
    function toStart() { row.toFirst(); row.forceActiveFocus() }

    Column {
        anchors { centerIn: parent; verticalCenterOffset: -20 * Look.u }
        spacing: 30 * Look.u
        Item {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 260 * Look.u; height: width
            Sign { anchors.fill: parent; size: parent.width; name: page.child.picture ? "face-" + page.child.picture : "" }
            Rectangle {
                anchors { right: parent.right; bottom: parent.bottom; margins: -26 * Look.u }
                width: 124 * Look.u; height: width; radius: width / 2; color: Look.surface
                border { width: 6 * Look.u; color: Look.ground }
                Sign { anchors.centerIn: parent; name: page.child.why === "used" ? "clock" : "moon"; size: 72 * Look.u; colour: Look.accent }
            }
        }
        Words {
            anchors.horizontalCenter: parent.horizontalCenter
            text: page.child.why === "used" ? qsTr("That was all for today, %1").arg(page.child.name) : page.child.why === "early" ? qsTr("Good morning, %1. It is still early").arg(page.child.name) : qsTr("Good night, %1").arg(page.child.name || "")
            font { pixelSize: 62 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u }
        }
        Words { anchors.horizontalCenter: parent.horizontalCenter; text: Child.again(page.child); color: Look.dim; font.pixelSize: 34 * Look.u }
        Item { width: 1; height: 20 * Look.u }
        ButtonRow {
            id: row
            focus: true
            anchors.horizontalCenter: parent.horizontalCenter
            size: 170 * Look.u
            gap: 90 * Look.u
            list: [
                { sign: "power", label: qsTr("Turn off"), run: () => page.power() },
                { sign: "lock", label: qsTr("More time"), run: () => page.more() },
                { sign: "people", label: qsTr("Somebody else"), run: () => page.other() }
            ]
        }
    }
}
