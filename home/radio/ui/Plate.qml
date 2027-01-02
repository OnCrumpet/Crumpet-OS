// A station as a coloured plate with its name, or an album or a podcast with its cover. Logos of stations would have to be
// fetched from each station, which would learn that somebody looks at a list.
import QtQuick
import "../ui"

Item {
    id: plate
    property var item: ({})
    property bool chosen: false
    property bool own: false            // with a heart
    property bool on: false             // it plays now
    property real letters: 34 * Look.u
    readonly property bool album: ["album", "playlist"].includes(item.kind)
    /// Always the same one for a station.
    readonly property real hue: { let sum = 7; for (const c of String(item.id || item.name || "")) sum = Math.imul(sum ^ c.charCodeAt(0), 16777619); return (Math.imul(sum ^ sum >>> 15, 2246822519) >>> 0) % 360 / 360 }
    scale: chosen ? 1.05 : 1
    Behavior on scale { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }

    Rectangle {
        anchors { fill: parent; margins: -7 * Look.u }
        radius: 24 * Look.u
        color: "transparent"
        border { width: 4 * Look.u; color: Look.text }
        visible: plate.chosen
    }
    Rectangle {
        anchors.fill: parent
        radius: Look.corner
        // Dark enough for white letters, whatever the colour.
        color: Look.contrast ? "#000000" : plate.album || image.status === Image.Ready ? Look.surface : Qt.hsla(plate.hue, 0.48, 0.27, 1)
        border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
        Sign { visible: plate.album && image.status !== Image.Ready; anchors.centerIn: parent; name: "music"; size: Math.min(parent.width, parent.height) * 0.3; colour: Look.dim; opacity: 0.6 }
    }
    Words {
        visible: !plate.album && image.status !== Image.Ready
        anchors { fill: parent; margins: 24 * Look.u; rightMargin: (plate.own || plate.on ? 68 : 24) * Look.u }
        text: plate.item.name || ""
        color: "#ffffff"
        wrapMode: Text.Wrap
        maximumLineCount: 3
        verticalAlignment: Text.AlignVCenter
        font { pixelSize: plate.letters; weight: Font.Bold }
    }
    Image {
        id: image
        /// Counts up to ask once more for one that was missing.
        property int asked: 0
        anchors.fill: parent
        sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio / 40) * 40, Math.ceil(height * Screen.devicePixelRatio / 40) * 40)
        source: plate.item.cover && width > 0 ? "image://cover/" + encodeURIComponent(plate.item.cover) + (asked ? "#" + asked : "") : ""
        // On the first page the plates are wide. A cover is there as a whole, as its name is often written on it.
        fillMode: plate.width > 1.3 * plate.height ? Image.PreserveAspectFit : Image.PreserveAspectCrop
        asynchronous: true
        cache: false                    // image://cover keeps them itself, and knows how many
        opacity: status === Image.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
    }
    // A shared folder answers after its music is on the screen already.
    Connections {
        target: library
        function onFreshChanged() { if (image.status === Image.Error) image.asked++ }
    }
    Column {
        anchors { right: parent.right; top: parent.top; margins: 14 * Look.u }
        spacing: 10 * Look.u
        Repeater {
            model: [...(plate.on ? ["sound"] : []), ...(plate.own ? ["heart"] : [])]
            Rectangle {
                required property string modelData
                width: 44 * Look.u; height: width; radius: width / 2
                color: "#b3000000"
                Sign { anchors.centerIn: parent; name: parent.modelData; size: 26 * Look.u; colour: Look.accent }
            }
        }
    }
}
