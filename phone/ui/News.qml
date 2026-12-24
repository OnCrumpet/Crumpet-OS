// One thing an app said. Touch it to go there, push it aside to be rid of it.
import QtQuick
import "../ui"

Item {
    id: news
    property var item: ({ answers: [] })
    property bool pops: false
    signal answered(string key)
    signal dropped
    // The answers come as key, words, key, words. The one called "default" is the touch itself.
    readonly property var buttons: {
        const list = []
        for (let i = 0; i + 1 < item.answers.length; i += 2) if (item.answers[i] !== "default") list.push({ key: item.answers[i], label: item.answers[i + 1] })
        return list.slice(0, 3)
    }
    height: inside.height + 26 * Look.u
    Rectangle {
        id: card
        width: parent.width; height: parent.height
        radius: 18 * Look.u
        color: news.pops ? "#fa1a1f2b" : "#1a1f2b"
        border { width: 1; color: news.item.urgent ? Look.bad : Look.line }
        opacity: 1 - Math.abs(x) / width
        Behavior on x { enabled: !aside.active; NumberAnimation { duration: Look.quick } }
        TapHandler { onTapped: news.answered("default") }
        DragHandler {
            id: aside
            yAxis.enabled: false
            onActiveChanged: if (!active) { if (Math.abs(card.x) > card.width * 0.35 || Math.abs(centroid.velocity.x) > 600) news.dropped(); else card.x = 0 }
        }
        Image { id: picture; anchors { left: parent.left; top: parent.top; margins: 14 * Look.u } width: 34 * Look.u; height: width; sourceSize: Qt.size(104, 104); source: Look.icon(news.item.icon) }
        Column {
            id: inside
            anchors { left: picture.right; leftMargin: 12 * Look.u; right: parent.right; rightMargin: 14 * Look.u; top: parent.top; topMargin: 12 * Look.u }
            spacing: 3 * Look.u
            Item {
                width: parent.width; height: title.height
                Words { id: title; anchors.left: parent.left; width: parent.width - time.width - 8 * Look.u; text: news.item.title || ""; font { pixelSize: 15 * Look.u; weight: Font.DemiBold } }
                Words { id: time; anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: news.item.time || ""; color: Look.dim; font.pixelSize: 12 * Look.u }
            }
            Words { width: parent.width; visible: text !== ""; text: news.item.text || ""; color: Look.dim; wrapMode: Text.Wrap; maximumLineCount: news.pops ? 2 : 4; font.pixelSize: 14 * Look.u }
            Row {
                visible: news.buttons.length > 0
                topPadding: 8 * Look.u
                spacing: 8 * Look.u
                Repeater {
                    model: news.buttons
                    Rectangle {
                        // Whoever takes a call may be in a hurry.
                        readonly property bool big: !!news.item.rings
                        required property var modelData
                        width: big ? (inside.width - 8 * Look.u * (news.buttons.length - 1)) / news.buttons.length : words.width + 28 * Look.u; height: (big ? 52 : 36) * Look.u; radius: height / 2; color: "#262d3b"
                        Words { id: words; anchors.centerIn: parent; text: parent.modelData.label; font { pixelSize: 13.5 * Look.u; weight: Font.DemiBold } }
                        TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: news.answered(parent.modelData.key) }
                    }
                }
            }
        }
    }
}
