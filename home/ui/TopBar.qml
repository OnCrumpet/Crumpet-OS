// The time, and the ways to what is not an app.
import QtQuick

FocusScope {
    id: bar
    signal wanted(string what)
    property int messages: 0           // that nobody has read yet
    height: 72 * Look.u

    Row {
        anchors { left: parent.left; leftMargin: Look.side; verticalCenter: parent.verticalCenter }
        spacing: 22 * Look.u
        Words { id: clock; text: device.time; font { pixelSize: 44 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } } }
        // Makes room where the letters are large and there is more to say on the other side.
        Words { id: date; visible: clock.width + implicitWidth + 2 * parent.spacing + Look.side < bar.free; text: device.date; color: Look.dim; anchors.baseline: clock.baseline; font.pixelSize: 28 * Look.u }
        // Only where Weather and clock was told to show it here, and only where there is room.
        Row {
            id: sky
            anchors.verticalCenter: date.verticalCenter
            visible: bells.glance.sign !== undefined && date.visible && clock.width + date.width + width + 3 * parent.spacing + Look.side < bar.free
            spacing: 10 * Look.u
            Accessible.role: Accessible.StaticText
            Accessible.name: bells.glance.sign === undefined ? "" : bells.glance.warm + "°, " + bells.glance.place
            Sign { name: bells.glance.sign || ""; size: 36 * Look.u; colour: Look.dim; anchors.verticalCenter: parent.verticalCenter }
            Words { text: bells.glance.sign === undefined ? "" : bells.glance.warm + "°"; color: Look.dim; font.pixelSize: 28 * Look.u; anchors.verticalCenter: parent.verticalCenter }
        }
    }

    // Up to where the buttons begin, from whichever side one reads.
    readonly property real free: width - Look.side - view.width
    // Not in the list: it would be made anew with every song.
    readonly property string heard: playing.plays ? playing.now.title || playing.now.app || "" : before
    property string before
    onHeardChanged: before = heard
    // A radio may only stop to load. The button stays for as long as the remote is on it.
    readonly property bool plays: playing.plays
    property bool played: false
    function look() { played = plays || (activeFocus && at === "playing") }
    Component.onCompleted: look()
    onPlaysChanged: look()
    onActiveFocusChanged: Qt.callLater(look)
    onAtChanged: Qt.callLater(look) // Not before the remote has moved on.
    readonly property var buttons: [
        ...(played ? [{ what: "playing", sign: "music", say: qsTr("Playing now"), quiet: true }] : []),
        { what: "ask", sign: "search", label: roomy ? qsTr("Find something") : "", say: qsTr("Find something"), plain: true },
        ...(device.update === "restart" ? [{ what: "update", sign: "update", label: qsTr("Update ready") }]
          : device.update === "installing" ? [{ what: "update", sign: "update", label: device.updateDone + "%" }] : []),
        ...(messages ? [{ what: "messages", sign: "bell", label: messages > 9 ? "9+" : String(messages), say: qsTr("New messages") }] : []),
        ...(family.children.length ? [{ what: "who", sign: "people", label: "", say: qsTr("Who is watching") }] : []),
        { what: "network", label: "", say: qsTr("Network"),
          sign: network.kind === "cable" ? "cable" : network.kind === "none" ? "offline" : network.strength > 66 ? "wifi-3" : network.strength > 33 ? "wifi-2" : "wifi-1" },
        { what: "sound", sign: sound.muted || !sound.works ? "silent" : "sound", label: "", say: qsTr("Sound") },
        { what: "settings", sign: "settings", label: "", say: qsTr("Settings") },
        { what: "power", sign: "power", label: "", say: qsTr("Power") }
    ]
    // Large letters leave less room.
    readonly property bool tight: width <= 1600 * Look.u
    // The title of what plays needs that room. With large letters so does an update.
    readonly property bool roomy: !played && !(tight && ["restart", "installing"].includes(device.update))
    property string at: "ask"
    /// From the tiles one always comes to the same button, the one that most people look for.
    function toFirst() { at = "ask"; view.currentIndex = buttons.findIndex(b => b.what === at) }
    ListView {
        id: view
        focus: true
        anchors { right: parent.right; rightMargin: Look.side; verticalCenter: parent.verticalCenter }
        width: contentWidth
        height: 72 * Look.u
        orientation: ListView.Horizontal
        interactive: false
        keyNavigationEnabled: true
        spacing: 14 * Look.u
        model: bar.buttons
        // The list begins at its first one again, which is not where somebody was.
        onModelChanged: {
            if (!bar.buttons.some(b => b.what === bar.at)) bar.at = "ask"
            currentIndex = bar.buttons.findIndex(b => b.what === bar.at)
        }
        Component.onCompleted: currentIndex = Math.max(0, bar.buttons.findIndex(b => b.what === bar.at))
        Keys.onPressed: event => {
            const by = event.key === Qt.Key_Left ? -1 : event.key === Qt.Key_Right ? 1 : 0
            const next = currentIndex + (bar.LayoutMirroring.enabled ? -by : by)
            if (by) Look.click(next < 0 || next >= count ? "edge" : "move")
            if (by && next >= 0 && next < count) bar.at = bar.buttons[next].what
            event.accepted = false
        }
        delegate: Rectangle {
            id: button
            required property var modelData
            required property int index
            readonly property string label: modelData.quiet ? bar.heard : modelData.label || ""
            readonly property bool chosen: ListView.isCurrentItem && bar.activeFocus
            focus: ListView.isCurrentItem
            height: 72 * Look.u
            width: inside.width + 40 * Look.u
            radius: height / 2
            color: chosen ? Look.text : label && !modelData.quiet && !modelData.plain ? Look.deepAccent : Look.contrast ? Look.panel : "#14ffffff"
            border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
            Accessible.role: Accessible.Button
            Accessible.name: label || modelData.say
            readonly property var spoken: [modelData.say, label === modelData.say ? "" : label]
            Press { id: press; onPressed: { Look.click("ok"); bar.wanted(button.modelData.what) } }
            Keys.onPressed: event => press.keyDown(event)
            TapHandler { onTapped: bar.wanted(button.modelData.what) }
            Row {
                id: inside
                anchors.centerIn: parent
                spacing: 12 * Look.u
                Sign { name: button.modelData.quiet && !bar.plays ? "pause" : button.modelData.sign; colour: button.chosen ? Look.onLight : Look.text; anchors.verticalCenter: parent.verticalCenter }
                Words {
                    // What a sign means is said once the remote is on it.
                    // With large letters there is only room for it as long as no other one says what it is.
                    readonly property real most: (button.modelData.plain && bar.tight ? 240 : !button.modelData.quiet || !bar.tight ? 420 : !bar.activeFocus || button.chosen ? 230 : 110) * Look.u
                    width: Math.min(implicitWidth, most)
                    // The word of the one that the remote is on comes first.
                    visible: text !== "" && !(button.modelData.plain && bar.tight && bar.activeFocus && !button.chosen)
                    text: button.label || (button.chosen ? button.modelData.say : "")
                    color: button.chosen ? Look.onLight : Look.text
                    // Where there is little room, a title takes two lines.
                    readonly property bool two: bar.tight && !!(button.modelData.quiet || button.modelData.plain)
                    wrapMode: two ? Text.Wrap : Text.NoWrap
                    maximumLineCount: two ? 2 : 1
                    lineHeight: lineCount > 1 ? 0.9 : 1
                    font { pixelSize: (two && whole.width > most ? 21 : 26) * Look.u; weight: Font.DemiBold }
                    TextMetrics { id: whole; font { family: Look.font; pixelSize: 26 * Look.u; weight: Font.DemiBold } text: button.label }
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }
}
