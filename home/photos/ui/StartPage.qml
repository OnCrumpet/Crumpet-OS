// A row of albums for this device and for each stick.
import QtQuick
import "../ui"

FocusScope {
    id: page
    signal opened(string id)
    signal leave
    signal send
    // A stick with something on it is why someone opened this, so it comes first.
    readonly property var places: library.places.filter(place => place.albums.length > 0)
        .sort((a, b) => (a.id === "device" ? 1 : 0) - (b.id === "device" ? 1 : 0))
    readonly property bool looking: library.places.some(place => place.looking)
    readonly property bool canSend: places.length === 0 && !looking && phone.app !== ""
    // Which album the remote is on. The lists are made anew when something is found.
    property string stay: ""
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true

    Press { id: press; onPressed: page.send() }
    Keys.onPressed: event => {
        if (press.isBack(event.key) && !event.isAutoRepeat) { event.accepted = true; page.leave() }
        else if (page.canSend) press.keyDown(event)
    }

    Row {
        anchors { left: parent.left; leftMargin: Look.side }
        y: 70 * Look.u
        spacing: 24 * Look.u
        Words { text: qsTr("Photos"); font { pixelSize: 64 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
        Words { visible: page.looking && page.places.length > 0; anchors.baseline: parent.children[0].baseline; text: qsTr("Looking for more…"); color: Look.dim }
    }

    Column {
        anchors.centerIn: parent
        width: 1000 * Look.u
        spacing: 26 * Look.u
        visible: page.places.length === 0
        Sign { anchors.horizontalCenter: parent.horizontalCenter; name: "photos"; size: 130 * Look.u; colour: Look.dim }
        Words {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: page.looking ? qsTr("Looking for photos…") : qsTr("No photos here yet")
            font { pixelSize: 44 * Look.u; weight: Font.DemiBold }
        }
        Words {
            width: parent.width
            visible: page.canSend
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: Look.dim
            font.pixelSize: 28 * Look.u
            text: qsTr("Your phone can send photos and videos here. There is no app to install.")
        }
        // The only thing to press here, so the remote is always on it.
        Knob {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: page.canSend
            chosen: visible && page.activeFocus
            sign: "phone"
            text: qsTr("Send from a phone")
            onPressed: page.send()
        }
        Words {
            width: parent.width
            topPadding: page.canSend ? 34 * Look.u : 0
            visible: !page.looking
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: Look.dim
            font.pixelSize: 28 * Look.u
            text: qsTr("Plug in a USB stick or a memory card with photos or videos. They show up here by themselves.")
        }
    }

    ListView {
        id: rows
        anchors { fill: parent; topMargin: 190 * Look.u }
        focus: true
        clip: true
        model: page.places
        spacing: 24 * Look.u
        highlightMoveDuration: Look.smooth
        highlightMoveVelocity: -1
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: 0
        preferredHighlightEnd: height * 0.75
        cacheBuffer: 1000
        function mend() {
            const at = page.places.findIndex(place => page.stay.startsWith(place.id + "\n"))
            currentIndex = Math.max(0, at)
        }
        onModelChanged: mend()
        delegate: FocusScope {
            id: row
            required property var modelData
            required property int index
            readonly property bool current: ListView.isCurrentItem && page.activeFocus
            focus: ListView.isCurrentItem
            width: rows.width
            height: 420 * Look.u
            Words {
                anchors { left: parent.left; leftMargin: Look.side }
                text: row.modelData.name
                color: row.current ? Look.text : Look.dim
                font { pixelSize: 30 * Look.u; weight: Font.DemiBold }
            }
            ListView {
                id: cards
                y: 64 * Look.u
                width: parent.width
                height: 330 * Look.u
                focus: true
                orientation: ListView.Horizontal
                spacing: 32 * Look.u
                leftMargin: Look.side
                rightMargin: Look.side
                preferredHighlightBegin: Look.side
                preferredHighlightEnd: width - Look.side
                highlightRangeMode: ListView.ApplyRange
                highlightMoveDuration: Look.smooth
                highlightMoveVelocity: -1
                model: row.modelData.albums
                Component.onCompleted: {
                    const at = row.modelData.albums.findIndex(album => album.id === page.stay)
                    if (at > 0) { currentIndex = at; positionViewAtIndex(at, ListView.Contain) }
                }
                delegate: Item {
                    id: card
                    required property var modelData
                    required property int index
                    readonly property bool chosen: ListView.isCurrentItem && row.current
                    onChosenChanged: if (chosen) page.stay = modelData.id
                    Component.onCompleted: if (chosen) page.stay = modelData.id
                    focus: ListView.isCurrentItem
                    width: 400 * Look.u
                    height: 225 * Look.u
                    z: chosen ? 1 : 0
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.name + ", " + about.text
                    Accessible.focused: chosen
                    Press { id: ok; onPressed: page.opened(card.modelData.id) }
                    Keys.onPressed: event => ok.keyDown(event)
                    TapHandler { onTapped: { rows.currentIndex = row.index; cards.currentIndex = card.index; page.opened(card.modelData.id) } }
                    Item {
                        y: 14 * Look.u
                        width: parent.width
                        height: parent.height
                        scale: card.chosen ? 1.06 : 1
                        Behavior on scale { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }
                        Rectangle {
                            anchors { fill: parent; margins: -7 * Look.u }
                            radius: 12 * Look.u
                            color: "transparent"
                            border { width: 4 * Look.u; color: Look.text }
                            opacity: card.chosen ? 1 : 0
                        }
                        Picture { anchors.fill: parent; path: card.modelData.cover; video: card.modelData.video; turn: card.modelData.turn }
                    }
                    Column {
                        anchors { top: parent.bottom; topMargin: 36 * Look.u }
                        width: parent.width
                        Words { width: parent.width; text: card.modelData.name; color: card.chosen ? Look.text : Look.dim; font { pixelSize: 26 * Look.u; weight: Font.DemiBold } }
                        Words {
                            id: about
                            width: parent.width
                            text: (card.modelData.about ? card.modelData.about + " · " : "") + Number(card.modelData.count).toLocaleString(Qt.locale(), "f", 0)
                            color: Look.dim
                            font.pixelSize: 22 * Look.u
                        }
                    }
                }
            }
        }
    }
}
