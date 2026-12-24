// A child's time is over, or it is too early or too late. Says why and until when.
import QtQuick

FocusScope {
    id: page
    signal more
    signal other
    signal power
    readonly property var child: family.child || ({})
    // The largest text leaves less room, and the buttons must stay on the screen.
    readonly property bool tight: height < 860 * Look.u
    readonly property var spokenTitle: [why.text, again.text]
    function toStart() { row.toFirst(); row.forceActiveFocus() }

    Column {
        anchors { centerIn: parent; verticalCenterOffset: -20 * Look.u }
        spacing: (page.tight ? 18 : 30) * Look.u
        Item {
            anchors.horizontalCenter: parent.horizontalCenter
            id: face
            width: Math.max(120 * Look.u, Math.min(260 * Look.u, page.height - 500 * Look.u)); height: width
            Sign { anchors.fill: parent; size: parent.width; name: page.child.picture ? "face-" + page.child.picture : "" }
            Rectangle {
                anchors { right: parent.right; bottom: parent.bottom; margins: -face.width * 0.1 }
                width: face.width * 0.48; height: width; radius: width / 2; color: Look.surface
                border { width: 6 * Look.u; color: Look.ground }
                Sign { anchors.centerIn: parent; name: page.child.why === "used" ? "clock" : "moon"; size: face.width * 0.28; colour: Look.accent }
            }
        }
        Words {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(implicitWidth, page.width - 2 * Look.side)
            id: why
            text: page.child.why === "used" ? qsTr("That was all for today, %1").arg(page.child.name) : page.child.why === "early" ? qsTr("Good morning, %1. It is still early").arg(page.child.name) : qsTr("Good night, %1").arg(page.child.name || "")
            font { pixelSize: 62 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u }
        }
        Words { anchors.horizontalCenter: parent.horizontalCenter; id: again; text: Child.again(page.child); color: Look.dim; font.pixelSize: 34 * Look.u }
        Item { width: 1; height: 20 * Look.u }
        ButtonRow {
            id: row
            focus: true
            anchors.horizontalCenter: parent.horizontalCenter
            size: (page.tight ? 130 : 170) * Look.u
            gap: (page.tight ? 140 : 110) * Look.u
            list: [
                { sign: "power", label: qsTr("Turn off"), run: () => page.power() },
                { sign: "lock", label: qsTr("More time"), run: () => page.more() },
                { sign: "people", label: qsTr("Somebody else"), run: () => page.other() }
            ]
        }
    }
}
