// A plate with what there is to say about it below.
import QtQuick
import "../ui"

Item {
    id: card
    property var item: ({})
    property bool chosen: false
    property alias own: plate.own
    property alias on: plate.on
    property real tall: 200 * Look.u
    property string about: ""
    signal pressed
    height: tall + (album ? 100 : 60) * Look.u
    readonly property bool album: ["album", "playlist", "show", "episode"].includes(item.kind)
    z: chosen ? 1 : 0
    Accessible.role: Accessible.Button
    Accessible.name: [item.name, about].filter(one => one).join(", ")
    Accessible.focused: chosen
    Plate { id: plate; width: parent.width; height: card.tall; item: card.item; chosen: card.chosen }
    Column {
        anchors { top: plate.bottom; topMargin: 14 * Look.u }
        width: parent.width
        // The plate of a station says its name already.
        Words { visible: card.album; width: parent.width; height: 34 * Look.u; verticalAlignment: Text.AlignVCenter; text: card.item.name || ""; color: card.chosen ? Look.text : Look.dim; font { pixelSize: 27 * Look.u; weight: Font.DemiBold } }
        Words { width: parent.width; height: 36 * Look.u; verticalAlignment: Text.AlignVCenter; text: card.about; color: Look.dim; font.pixelSize: 26 * Look.u }
    }
    TapHandler { onTapped: card.pressed() }
}
