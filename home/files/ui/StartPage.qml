// A row for what came last, for this device, for the home network and for what is plugged in.
import QtQuick
import "../photos" as Photos
import "../ui"

FocusScope {
    id: page
    signal opened(string path)
    signal showIn(string path)
    signal leave
    signal ask(var what)
    property string stay: "device\n"    // Row and card the remote is on. The rows are made anew.
    readonly property string spokenTitle: qsTr("Files")
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true

    function open(card) { if (card.kind === "file") opener.open(card.path); else opened(card.path) }
    function more(card) {
        if (card.kind === "file") ask({ title: card.name, text: card.about, choices: [
            { label: qsTr("Open"), sign: "open", run: () => opener.open(card.path) },
            { label: qsTr("Show it in its folder"), about: qsTr("There it can be moved, copied or deleted."), sign: "folder", run: () => page.showIn(card.path) }] })
        else if (card.kind === "net") ask({ title: card.name, text: card.about, choices: [
            { label: qsTr("Open"), sign: "open", run: () => page.opened(card.path) },
            { label: qsTr("Take it off this page"), about: qsTr("Its files stay where they are. The password for it is forgotten."), sign: "close", run: () => network.forget(card.path) }] })
    }

    Press { id: press }
    Keys.onPressed: event => { if (press.isBack(event.key)) { event.accepted = true; if (!event.isAutoRepeat) page.leave() } }

    Item {
        anchors { left: parent.left; right: parent.right; leftMargin: Look.side; rightMargin: Look.side }
        y: 62 * Look.u
        height: 84 * Look.u
        Words { anchors { left: parent.left; verticalCenter: parent.verticalCenter } text: qsTr("Files"); font { pixelSize: 64 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
        Words { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: places.room; color: Look.dim }
    }

    ListView {
        id: rows
        anchors { fill: parent; topMargin: 180 * Look.u }
        focus: true
        clip: true
        model: places.rows
        spacing: 10 * Look.u
        bottomMargin: 60 * Look.u
        highlightMoveDuration: Look.smooth
        highlightMoveVelocity: -1
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: 0
        preferredHighlightEnd: height * 0.8
        onModelChanged: { currentIndex = Math.max(0, places.rows.findIndex(row => page.stay.startsWith(row.id + "\n"))); Qt.callLater(positionViewAtIndex, currentIndex, ListView.Contain) }
        delegate: FocusScope {
            id: row
            required property var modelData
            required property int index
            readonly property bool current: ListView.isCurrentItem && page.activeFocus
            readonly property string spokenTitle: modelData.name
            focus: ListView.isCurrentItem
            width: rows.width
            height: 372 * Look.u
            Words {
                anchors { left: parent.left; leftMargin: Look.side }
                text: row.modelData.name
                color: row.current ? Look.text : Look.dim
                font { pixelSize: 30 * Look.u; weight: Font.DemiBold }
            }
            ListView {
                id: cards
                y: 48 * Look.u
                width: parent.width
                height: 320 * Look.u
                focus: true
                orientation: ListView.Horizontal
                spacing: 28 * Look.u
                leftMargin: Look.side
                rightMargin: Look.side
                preferredHighlightBegin: Look.side
                preferredHighlightEnd: width - Look.side
                highlightRangeMode: ListView.ApplyRange
                highlightMoveDuration: Look.smooth
                highlightMoveVelocity: -1
                model: row.modelData.cards
                Component.onCompleted: {
                    const at = row.modelData.cards.findIndex(card => page.stay === row.modelData.id + "\n" + card.path)
                    if (at > 0) { currentIndex = at; positionViewAtIndex(at, ListView.Contain) }
                }
                delegate: Item {
                    id: card
                    required property var modelData
                    required property int index
                    readonly property bool chosen: ListView.isCurrentItem && row.current
                    readonly property var spoken: [modelData.name, modelData.about]
                    onChosenChanged: if (chosen) page.stay = row.modelData.id + "\n" + modelData.path
                    focus: ListView.isCurrentItem
                    width: 300 * Look.u
                    height: 176 * Look.u
                    z: chosen ? 1 : 0
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.name + (modelData.about ? ", " + modelData.about : "")
                    Accessible.focused: chosen
                    Press { id: ok; holds: true; onPressed: page.open(card.modelData); onHeld: page.more(card.modelData) }
                    onActiveFocusChanged: if (!activeFocus) ok.letGo()
                    Keys.onPressed: event => ok.keyDown(event)
                    Keys.onReleased: event => ok.keyUp(event)
                    TapHandler { onTapped: { rows.currentIndex = row.index; cards.currentIndex = card.index; page.open(card.modelData) } }
                    Item {
                        id: plate
                        y: 14 * Look.u
                        width: parent.width
                        height: parent.height
                        scale: card.chosen ? 1.06 : 1
                        Behavior on scale { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }
                        Rectangle {
                            anchors { fill: parent; margins: -7 * Look.u }
                            radius: 14 * Look.u
                            color: "transparent"
                            border { width: 4 * Look.u; color: Look.text }
                            opacity: card.chosen ? 1 : 0
                        }
                        Photos.Picture { visible: !!card.modelData.picture; anchors.fill: parent; path: card.modelData.picture ? card.modelData.path : ""; video: !!card.modelData.video }
                        Rectangle {
                            visible: !card.modelData.picture
                            anchors.fill: parent
                            radius: 10 * Look.u
                            color: Look.surface
                            border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                            Sign { anchors.centerIn: parent; name: card.modelData.sign; size: 76 * Look.u; colour: card.chosen ? Look.accent : Look.dim }
                        }
                    }
                    Column {
                        anchors { top: plate.bottom; topMargin: 18 * Look.u }
                        width: parent.width
                        Words { width: parent.width; text: card.modelData.name; color: card.chosen ? Look.text : Look.dim; font { pixelSize: 26 * Look.u; weight: Font.DemiBold } }
                        Words { width: parent.width; text: card.modelData.about; color: Look.dim; font.pixelSize: 22 * Look.u; wrapMode: Text.Wrap; maximumLineCount: 2 }
                    }
                }
            }
        }
    }
}
