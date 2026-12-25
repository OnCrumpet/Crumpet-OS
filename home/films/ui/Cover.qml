// The cover of a film. One that has none gets a picture out of the film, cut to the same shape.
import QtQuick
import "../ui"

Item {
    id: cover
    property var item: ({})
    property bool chosen: false
    property bool wide: false           // for an episode
    property bool plain: false          // without the marks
    readonly property real corner: 12 * Look.u
    scale: chosen ? 1.05 : 1
    Behavior on scale { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }

    Rectangle {
        anchors { fill: parent; margins: -7 * Look.u }
        radius: cover.corner
        color: "transparent"
        border { width: 4 * Look.u; color: Look.text }
        visible: cover.chosen
    }
    Rectangle {
        anchors.fill: parent
        color: Look.surface
        border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
        Sign { visible: image.status !== Image.Ready; anchors.centerIn: parent; name: "film"; size: 64 * Look.u; colour: Look.dim; opacity: 0.6 }
    }
    Image {
        id: image
        /// Counts up to ask once more for one that was missing.
        property int asked: 0
        anchors.fill: parent
        sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio / 40) * 40, Math.ceil(height * Screen.devicePixelRatio / 40) * 40)
        source: cover.item.picture && width > 0 ? "image://cover/" + encodeURIComponent(cover.item.picture) + (asked ? "#" + asked : "") : ""
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: false                    // image://cover keeps them itself, and knows how many
        opacity: status === Image.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
    }
    // A shared folder answers after its films are on the screen already.
    Connections {
        target: library
        function onFreshChanged() { if (image.status === Image.Error) image.asked++ }
    }
    Rectangle {
        visible: !cover.plain && !!cover.item.whole
        anchors { right: parent.right; top: parent.top; margins: 12 * Look.u }
        width: 44 * Look.u; height: width; radius: width / 2
        color: "#d9000000"
        Sign { anchors.centerIn: parent; name: "check"; size: 28 * Look.u; colour: Look.accent }
    }
    Rectangle {
        visible: !cover.plain && (cover.item.share || 0) > 0
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12 * Look.u }
        height: 10 * Look.u; radius: height / 2
        color: "#b3000000"
        Rectangle { width: Math.max(height, parent.width * Math.min(1, cover.item.share || 0)); height: parent.height; radius: height / 2; color: Look.accent }
    }
}
