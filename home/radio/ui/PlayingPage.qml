// What plays now, large enough for the other end of the room. After a while without a press the screen goes
// dark, as music often plays for hours.
import QtQuick
import "../photos" as Photos
import "../ui"

FocusScope {
    id: page
    signal leave
    signal openShow(string feed)
    signal putInList(var ids)
    readonly property var now: radio.now
    readonly property bool station: !!now.station
    readonly property bool episode: !!now.episode
    readonly property var speeds: [1, 1.25, 1.5, 2, 0.8]
    readonly property bool plays: now.state === "playing" || now.state === "opening"
    property string at: "toggle"        // which button
    property bool bar: false            // the remote is on the bar with the time
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: device.rightToLeft ? Qt.Key_Left : Qt.Key_Right
    readonly property int backward: device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
    readonly property var buttons: [
        ...(now.previous ? [{ id: "previous", sign: episode ? "rewind" : "previous", text: episode ? qsTr("Back 15 seconds") : qsTr("Previous"), run: () => radio.previous() }] : []),
        { id: "toggle", sign: plays ? "pause" : "begin", text: plays ? qsTr("Pause") : qsTr("Play"), run: () => radio.toggle() },
        ...(now.next ? [{ id: "next", sign: episode ? "ahead" : "next", text: episode ? qsTr("On 30 seconds") : qsTr("Next"), run: () => radio.next() }] : []),
        ...(station ? [{ id: "own", sign: "heart", on: now.own, text: now.own ? qsTr("Take it off your stations") : qsTr("Keep this station"), run: () => radio.keep(now.id, !now.own) }] : []),
        ...(!station && !episode && now.id ? [{ id: "list", sign: "list", text: qsTr("Add to a playlist"), run: () => page.putInList([now.id]) }] : []),
        ...(episode ? [{ id: "speed", word: times(radio.speed), text: qsTr("Speed: %1").arg(times(radio.speed)), run: () => radio.speed = speeds[(speeds.indexOf(radio.speed) + 1) % speeds.length] },
            { id: "all", sign: "list", text: qsTr("All episodes"), run: () => page.openShow(now.feed) }] : [])
    ]
    readonly property int button: Math.max(0, buttons.findIndex(one => one.id === at))
    readonly property var here: buttons[button] || {}
    readonly property string says: now.state === "opening" ? (station ? qsTr("Connecting…") : qsTr("Opening…")) : now.state === "paused" ? qsTr("Paused") : ""
    readonly property var spokenTitle: [now.name || "", now.said || now.by || ""]
    function times(speed) { return Number(speed).toLocaleString(Qt.locale(), "f", speed === Math.round(speed) ? 0 : speed === 0.8 || speed === 1.5 ? 1 : 2) + "×" }
    function time(seconds) {
        const two = number => String(number).padStart(2, "0"), minutes = Math.floor(seconds / 60)
        return (minutes >= 60 ? Math.floor(minutes / 60) + ":" + two(minutes % 60) : minutes) + ":" + two(seconds % 60)
    }
    function enter() { at = "toggle"; bar = false; wake() }
    onStationChanged: bar = false

    property bool dark: false
    function wake() { dark = false; rest.restart() }
    Timer { id: rest; interval: 180000; running: page.visible && page.Window.active && !aloud.on; onTriggered: page.dark = page.visible }
    onVisibleChanged: if (!visible) dark = false

    Press { id: press; onPressed: if (page.bar) radio.toggle(); else page.here.run() }
    Keys.onPressed: event => {
        const key = event.key, was = dark
        wake()
        event.accepted = true
        // The first press only brings the picture back, as one cannot see what it would do.
        if (was) return
        if (press.isBack(key)) { if (!event.isAutoRepeat) leave() }
        else if (key === Qt.Key_Up) bar = false
        else if (key === Qt.Key_Down) bar = !station && radio.length > 0
        else if (key === backward || key === forward) {
            const by = key === forward ? 1 : -1
            if (bar) radio.seekBy(by * (!event.isAutoRepeat ? 10 : radio.length > 1200 ? 60 : 20))
            else at = buttons[Math.max(0, Math.min(buttons.length - 1, button + by))].id
        }
        else { event.accepted = false; press.keyDown(event) }
    }

    Item {
        id: lit
        focus: true
        anchors.fill: parent
        opacity: page.dark ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: Look.slow } }
        /// For the voice. The time is not news every second.
        readonly property var spoken: page.bar ? [qsTr("Left and right go back and on by 10 seconds")] : [page.here.text || ""]
        readonly property var spokenState: [page.says]
        Plate {
            id: plate
            anchors { left: parent.left; leftMargin: Look.side; verticalCenter: parent.verticalCenter; verticalCenterOffset: -30 * Look.u }
            width: 600 * Look.u
            height: width
            letters: 64 * Look.u
            item: page.station ? page.now : page.episode ? { kind: "show", id: page.now.feed, name: page.now.album, cover: page.now.cover } : { kind: "album", id: page.now.id, cover: page.now.cover }
        }
        Column {
            anchors { left: plate.right; leftMargin: 80 * Look.u; right: parent.right; rightMargin: Look.side; verticalCenter: plate.verticalCenter }
            spacing: 18 * Look.u
            Words { width: parent.width; height: 36 * Look.u; color: Look.accent; text: page.says || (page.station ? qsTr("Radio") : page.now.album || ""); font { pixelSize: 28 * Look.u; weight: Font.DemiBold } }
            Words { width: parent.width; text: page.now.name || ""; wrapMode: Text.Wrap; maximumLineCount: 3; font { pixelSize: 62 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
            Words { width: parent.width; height: Math.max(implicitHeight, 84 * Look.u); text: page.station ? page.now.said || "" : page.episode ? "" : page.now.by || ""; wrapMode: Text.Wrap; maximumLineCount: 2; color: Look.dim; font.pixelSize: 34 * Look.u }
            Row {
                spacing: 26 * Look.u
                Repeater {
                    model: page.buttons
                    Rectangle {
                        id: one
                        required property var modelData
                        required property int index
                        readonly property bool chosen: !page.bar && page.button === index && page.activeFocus
                        width: 116 * Look.u; height: width; radius: width / 2
                        color: chosen ? Look.text : Look.contrast ? "#000000" : "#30ffffff"
                        border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                        scale: chosen ? 1.08 : 1
                        Behavior on scale { NumberAnimation { duration: Look.quick } }
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.text
                        Accessible.focused: chosen
                        Sign { anchors.centerIn: parent; name: one.modelData.sign || ""; size: 52 * Look.u; colour: one.modelData.on ? (one.chosen ? Look.deepAccent : Look.accent) : one.chosen ? Look.onLight : Look.text }
                        Words { visible: !!one.modelData.word; anchors.centerIn: parent; text: one.modelData.word || ""; color: one.chosen ? Look.onLight : Look.text; font { pixelSize: 32 * Look.u; weight: Font.Bold } }
                        TapHandler { onTapped: { page.wake(); page.bar = false; page.at = one.modelData.id; one.modelData.run() } }
                    }
                }
            }
            // What the chosen button does, in words.
            Words { width: parent.width; height: 34 * Look.u; text: page.bar ? "" : page.here.text || ""; color: Look.dim; font.pixelSize: 26 * Look.u }
            Item {
                width: parent.width
                height: 74 * Look.u
                visible: !page.station
                Rectangle {
                    id: whole
                    anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: 12 * Look.u }
                    height: (page.bar ? 16 : 10) * Look.u; radius: height / 2
                    color: "#40ffffff"
                    border { width: Look.contrast ? 1 : 0; color: Look.line }
                    Rectangle { anchors.left: parent.left; width: radio.length > 0 ? parent.width * Math.min(1, radio.at / radio.length) : 0; height: parent.height; radius: height / 2; color: page.bar ? Look.text : Look.accent }
                }
                Words { anchors { left: parent.left; top: whole.bottom; topMargin: 12 * Look.u } text: page.time(radio.at); color: Look.dim; font.pixelSize: 24 * Look.u }
                Words { anchors { right: parent.right; top: whole.bottom; topMargin: 12 * Look.u } text: radio.length > 0 ? page.time(radio.length) : ""; color: Look.dim; font.pixelSize: 24 * Look.u }
            }
        }
        Words {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 56 * Look.u }
            visible: page.plays
            text: qsTr("It goes on playing when you go back or press Home.")
            color: Look.dim
            font.pixelSize: 26 * Look.u
        }
    }

    // Dark, with one line that never stays in one place, for screens that would keep a trace of it.
    Item {
        anchors.fill: parent
        opacity: page.dark ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Look.slow } }
        Rectangle { anchors.fill: parent; color: "#000000" }
        Column {
            id: line
            property real across: 0.3
            property real down: 0.4
            x: Look.side + (parent.width - 2 * Look.side - width) * across
            y: Look.side + (parent.height - 2 * Look.side - height) * down
            width: 900 * Look.u
            spacing: 10 * Look.u
            Words { width: parent.width; text: page.now.said || page.now.name || ""; color: "#8a90a0"; font { pixelSize: 40 * Look.u; weight: Font.DemiBold } }
            Words { width: parent.width; text: page.now.said ? page.now.name : page.now.by || ""; color: "#666c7a"; font.pixelSize: 28 * Look.u }
        }
        Timer { interval: 40000; repeat: true; running: page.dark; triggeredOnStart: true; onTriggered: { line.across = Math.random(); line.down = Math.random() } }
    }
    TapHandler { enabled: page.dark; onTapped: page.wake() }
}
