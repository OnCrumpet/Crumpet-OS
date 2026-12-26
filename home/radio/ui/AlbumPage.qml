// One album: its cover and its songs.
import QtQuick
import "../photos" as Photos
import "../ui"

FocusScope {
    id: page
    signal leave
    signal playing
    property string album: ""
    property var it: ({})
    property string zone: "knobs"       // or "list"
    property int knob: 0
    readonly property var songs: it.songs || []
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: device.rightToLeft ? Qt.Key_Left : Qt.Key_Right
    readonly property int backward: device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
    readonly property var spokenTitle: [it.name || "", it.by || ""]
    readonly property var knobs: [
        { sign: "begin", text: qsTr("Play"), run: () => page.play(0, false) },
        ...(songs.length > 1 ? [{ sign: "mixed", text: qsTr("Mixed"), run: () => page.play(0, true) }] : []),
        ...(radio.now.state ? [{ sign: "sound", text: qsTr("Playing now"), run: () => page.playing() }] : [])
    ]
    onKnobsChanged: knob = Math.max(0, Math.min(knob, knobs.length - 1))
    function time(seconds) { return seconds > 0 ? Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0") : "" }
    function enter(id) { album = id; it = library.album(id); zone = "knobs"; knob = 0; list.currentIndex = 0; list.positionViewAtBeginning() }
    function play(from, mixed) { radio.playAlbum(album, from, mixed); playing() }
    Connections {
        target: library
        enabled: page.visible
        function onChanged() { page.renew() }
        function onPlacesChanged() { page.renew() }
    }
    // It may have gone while another page was in front.
    onVisibleChanged: if (visible && album) Qt.callLater(renew)
    function renew() {
        const now = library.album(album)
        if (!now.name) { if (visible && !library.looking) leave(); return }
        const at = list.currentIndex
        it = now
        list.currentIndex = Math.max(0, Math.min(at, songs.length - 1))
    }

    Press { id: press; onPressed: if (page.zone === "knobs") { if (page.knobs[page.knob]) page.knobs[page.knob].run() } else page.play(list.currentIndex, false) }
    Keys.onPressed: event => {
        const key = event.key
        event.accepted = true
        if (press.isBack(key)) { if (!event.isAutoRepeat) leave() }
        else if (zone === "knobs") {
            if (key === backward) knob = Math.max(0, knob - 1)
            else if (key === forward) knob = Math.min(knobs.length - 1, knob + 1)
            else if (key === Qt.Key_Down) { if (songs.length) zone = "list" }
            else if (key !== Qt.Key_Up) { event.accepted = false; press.keyDown(event) }
        }
        else if (key === Qt.Key_Up) { if (list.currentIndex > 0) list.currentIndex--; else zone = "knobs" }
        else if (key === Qt.Key_Down) list.currentIndex = Math.min(songs.length - 1, list.currentIndex + 1)
        else if (key === Qt.Key_PageUp) list.currentIndex = Math.max(0, list.currentIndex - 8)
        else if (key === Qt.Key_PageDown) list.currentIndex = Math.min(songs.length - 1, list.currentIndex + 8)
        else if (key === backward || key === forward) return
        else { event.accepted = false; press.keyDown(event) }
    }

    Plate {
        id: cover
        anchors { left: parent.left; leftMargin: Look.side; top: parent.top; topMargin: 96 * Look.u }
        width: 520 * Look.u
        height: width
        item: Object.assign({ kind: "album" }, page.it)
    }
    Column {
        id: head
        anchors { left: cover.right; leftMargin: 64 * Look.u; right: parent.right; rightMargin: Look.side; top: cover.top }
        spacing: 14 * Look.u
        Words { width: parent.width; text: page.it.name || ""; wrapMode: Text.Wrap; maximumLineCount: 2; font { pixelSize: 54 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
        Words { width: parent.width; color: Look.dim; font.pixelSize: 28 * Look.u; text: [page.it.by, page.it.year, page.time(page.it.length || 0), page.it.place].filter(one => one).join(" · ") }
        Row {
            spacing: 16 * Look.u
            topPadding: 12 * Look.u
            Repeater {
                model: page.knobs
                Photos.Knob {
                    required property var modelData
                    required property int index
                    sign: modelData.sign
                    text: modelData.text
                    chosen: page.zone === "knobs" && page.knob === index && page.activeFocus
                    onPressed: { page.zone = "knobs"; page.knob = index; modelData.run() }
                }
            }
        }
    }
    ListView {
        id: list
        /// For the voice: a button, or the song.
        readonly property var spoken: {
            if (page.zone === "knobs") return [(page.knobs[page.knob] || {}).text]
            const one = page.songs[currentIndex] || {}
            return [one.title, one.by, page.time(one.length)]
        }
        focus: true
        anchors { left: head.left; right: head.right; top: head.bottom; topMargin: 30 * Look.u; bottom: parent.bottom }
        model: page.songs
        clip: true
        spacing: 6 * Look.u
        bottomMargin: 50 * Look.u
        keyNavigationEnabled: false
        highlightMoveDuration: Look.smooth
        highlightMoveVelocity: -1
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: height * 0.15
        preferredHighlightEnd: height * 0.85
        delegate: Rectangle {
            id: line
            required property var modelData
            required property int index
            readonly property bool chosen: page.zone === "list" && ListView.isCurrentItem && page.activeFocus
            readonly property bool on: radio.now.state !== "" && radio.now.id === modelData.id
            readonly property color ink: chosen ? Look.onLight : Look.text
            width: ListView.view.width
            height: 74 * Look.u
            radius: Look.corner
            color: chosen ? Look.text : "transparent"
            Accessible.role: Accessible.Button
            Accessible.name: modelData.title
            Accessible.focused: chosen
            Words { id: number; visible: !line.on; anchors { left: parent.left; leftMargin: 22 * Look.u; verticalCenter: parent.verticalCenter } width: 56 * Look.u; color: line.chosen ? line.ink : Look.dim; text: line.modelData.number || "" }
            Sign { visible: line.on; anchors { left: number.left; verticalCenter: parent.verticalCenter } name: "sound"; size: 32 * Look.u; colour: line.chosen ? line.ink : Look.accent }
            Column {
                anchors { left: number.right; leftMargin: 12 * Look.u; right: lasts.left; rightMargin: 24 * Look.u; verticalCenter: parent.verticalCenter }
                Words { width: parent.width; text: line.modelData.title; color: line.ink; font { pixelSize: 27 * Look.u; weight: Font.DemiBold } }
                Words { width: parent.width; visible: text !== ""; text: line.modelData.by; color: line.chosen ? line.ink : Look.dim; font.pixelSize: 24 * Look.u }
            }
            Words { id: lasts; anchors { right: parent.right; rightMargin: 22 * Look.u; verticalCenter: parent.verticalCenter } color: line.chosen ? line.ink : Look.dim; text: page.time(line.modelData.length); font.pixelSize: 24 * Look.u }
            TapHandler { onTapped: { page.zone = "list"; list.currentIndex = line.index; page.play(line.index, false) } }
        }
    }
}
