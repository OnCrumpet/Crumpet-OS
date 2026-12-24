// Lines to touch. Each is { label, about, says, sign, icon, kind, value, danger, run, change }, as
// in the TV's Lines.qml. A slider here gives where the finger is: change(0 to 100).
import QtQuick
import "../ui"

ListView {
    id: view
    property var list: []
    model: list.length
    spacing: 6 * Look.u
    clip: contentHeight > height
    interactive: contentHeight > height
    boundsBehavior: Flickable.StopAtBounds
    delegate: Item {
        id: line
        required property int index
        readonly property var it: view.list[index] || ({})
        readonly property bool stops: !!it.run && it.kind !== "says" && it.kind !== "head"
        width: ListView.view.width
        height: it.kind === "head" ? 38 * Look.u : Math.max(54 * Look.u, words.height + 20 * Look.u) + (it.kind === "slider" ? 30 * Look.u : 0)
        Accessible.role: Accessible.ListItem
        Accessible.name: it.label || ""
        Rectangle {
            anchors.fill: parent
            visible: line.it.kind !== "head"
            radius: 15 * Look.u
            color: line.it.kind === "says" ? "transparent" : press.pressed ? "#24ffffff" : "#0fffffff"
        }
        TapHandler { id: press; enabled: line.stops; onTapped: line.it.run() }
        Item {
            id: mark
            anchors { left: parent.left; leftMargin: 14 * Look.u }
            width: line.it.sign || line.it.icon ? 24 * Look.u : 0
            height: 54 * Look.u
            Sign { visible: !!line.it.sign; anchors.verticalCenter: parent.verticalCenter; name: line.it.sign || ""; size: 24 * Look.u; colour: line.it.danger ? Look.bad : Look.text }
            Image { visible: !!line.it.icon; anchors.centerIn: parent; width: 30 * Look.u; height: width; sourceSize: Qt.size(96, 96); source: line.it.icon ? Look.icon(line.it.icon) : "" }
        }
        Column {
            id: words
            anchors { left: mark.right; leftMargin: mark.width ? 14 * Look.u : 0; right: end.left; rightMargin: 10 * Look.u }
            y: line.it.kind === "head" ? 14 * Look.u : Math.max(10 * Look.u, (54 * Look.u - height) / 2)
            spacing: 2 * Look.u
            Words {
                width: parent.width
                text: line.it.label || ""
                horizontalAlignment: Text.AlignLeft   // where lines begin, whatever the language of a name
                color: line.it.kind === "head" ? Look.dim : line.it.danger ? Look.bad : Look.text
                font { pixelSize: (line.it.kind === "head" ? 13.5 : 16) * Look.u; weight: line.it.kind === "head" ? Font.DemiBold : Font.Medium }
                wrapMode: Text.Wrap
                maximumLineCount: 3
            }
            Words { width: parent.width; visible: text !== ""; text: line.it.about || ""; color: Look.dim; font.pixelSize: 13 * Look.u; wrapMode: Text.Wrap; maximumLineCount: 12 }
        }
        Row {
            id: end
            anchors { right: parent.right; rightMargin: 14 * Look.u }
            height: 54 * Look.u
            spacing: 8 * Look.u
            Words { visible: text !== ""; anchors.verticalCenter: parent.verticalCenter; text: line.it.says || ""; color: Look.dim; font { pixelSize: 14 * Look.u; features: { "tnum": 1 } } }
            Rectangle {
                visible: line.it.kind === "switch"
                anchors.verticalCenter: parent.verticalCenter
                width: 46 * Look.u; height: 27 * Look.u; radius: height / 2
                color: line.it.value ? Look.deepAccent : "#454c5c"
                Rectangle { width: 21 * Look.u; height: width; radius: width / 2; color: "white"; y: 3 * Look.u; x: line.it.value ? parent.width - width - y : y; Behavior on x { NumberAnimation { duration: Look.quick } } }
            }
            Sign { visible: line.it.kind === "choice" && !!line.it.value; anchors.verticalCenter: parent.verticalCenter; name: "check"; size: 22 * Look.u; colour: Look.accent }
            Sign { visible: line.it.kind === "go"; anchors.verticalCenter: parent.verticalCenter; name: place.rightToLeft ? "left" : "right"; size: 18 * Look.u; colour: Look.dim }
        }
        Slide {
            visible: line.it.kind === "slider"
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 14 * Look.u }
            height: 20 * Look.u
            value: line.it.value || 0
            onMoved: value => line.it.change(value)
        }
    }
}
