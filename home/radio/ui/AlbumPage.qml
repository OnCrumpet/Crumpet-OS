// One album, or one playlist: its cover and its songs.
import QtQuick
import "../photos" as Photos
import "../ui"

FocusScope {
    id: page
    signal leave
    signal playing
    signal openMusic
    /// These songs are to go into a playlist.
    signal putInList(var ids)
    /// What can be done with this song of the playlist, or with the playlist.
    signal ask(var what)
    signal wantsName
    signal told(string text)
    property string album: ""           // or the name of a playlist
    property bool mine: false           // it is a playlist
    property var it: ({})
    property string zone: "knobs"       // or "list"
    property int knob: 0
    /// While a song of a playlist is moved: where it was, and the others in their new order.
    property int moving: -1
    property var order: []
    readonly property var songs: moving >= 0 ? order : it.songs || []
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: device.rightToLeft ? Qt.Key_Left : Qt.Key_Right
    readonly property int backward: device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
    readonly property var spokenTitle: [it.name || "", it.by || ""]
    readonly property var knobs: [
        ...(songs.length || !mine ? [{ sign: "begin", text: qsTr("Play"), run: () => page.play(0, false) }] : [{ sign: "music", text: qsTr("Your music"), run: () => page.openMusic() }]),
        ...(songs.length > 1 ? [{ sign: "mixed", text: qsTr("Mixed"), run: () => page.play(0, true) }] : []),
        ...(radio.now.state ? [{ sign: "sound", text: qsTr("Playing now"), run: () => page.playing() }] : []),
        ...(!mine ? [{ sign: "list", text: qsTr("Add to a playlist"), run: () => page.putInList(page.songs.map(one => one.id)) }]
            // A child can put songs in and take them off, but not lose a whole list.
            : who.grown ? [{ sign: "settings", text: qsTr("Change"), run: () => page.change() }] : [])
    ]
    onKnobsChanged: knob = Math.max(0, Math.min(knob, knobs.length - 1))
    function time(seconds) { return seconds > 0 ? Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0") : "" }
    function look() { return mine ? playlists.list(album) : library.album(album) }
    function enter(id, isMine) { moving = -1; mine = !!isMine; album = id; it = look(); zone = "knobs"; knob = 0; list.currentIndex = 0; list.positionViewAtBeginning() }
    function play(from, mixed) {
        if (!songs.length) return
        if (mine && !mixed && zone === "list" && !songs[from].there) { told(qsTr("That song is not there now. Is its stick plugged in, or its folder open?")); return }
        if (mine) radio.playPlaylist(album, from, mixed); else radio.playAlbum(album, from, mixed)
        playing()
    }
    function change() {
        ask({ title: it.name, choices: [
            { label: qsTr("Rename"), sign: "keyboard", run: () => page.wantsName() },
            { label: qsTr("Delete"), sign: "bin", run: () => page.ask({ title: qsTr("Delete %1?").arg(page.it.name), text: qsTr("The songs stay where they are."), choices: [
                { label: qsTr("Keep it") },
                { label: qsTr("Delete"), danger: true, run: () => playlists.remove(page.album) }] }) }] })
    }
    function held() {
        const at = list.currentIndex, one = songs[at]
        if (!one) return
        if (!mine) { putInList([one.id]); return }
        ask({ title: one.title, choices: [
            ...(songs.length > 1 ? [{ label: qsTr("Move it"), about: qsTr("Up and down move it, OK puts it down."), sign: "move", run: () => page.lift(at, one) }] : []),
            { label: qsTr("Take it off this playlist"), sign: "close", run: () => playlists.take(page.album, at, one.line) },
            ...(one.there ? [{ label: qsTr("Add to a playlist"), sign: "list", run: () => page.putInList([one.id]) }] : [])] })
    }
    function lift(at, one) {
        // The file may have changed while the question was open.
        if (!songs[at] || songs[at].line !== one.line) return
        order = songs.slice()
        moving = at
    }
    function shift(by) {
        const at = list.currentIndex, to = at + by
        if (to < 0 || to >= order.length) return
        const all = order.slice(), one = all.splice(at, 1)[0]
        all.splice(to, 0, one)
        order = all
        list.currentIndex = to
    }
    function drop() {
        const from = moving, to = list.currentIndex, line = order[to].line
        moving = -1
        if (from !== to) playlists.move(album, from, to, line)
        renew()
    }
    Connections {
        target: library
        enabled: page.visible
        function onChanged() { page.renew() }
        function onPlacesChanged() { page.renew() }
    }
    Connections {
        target: playlists
        enabled: page.visible && page.mine
        function onChanged() { page.renew() }
        function onRenamed(from, to) { if (page.album === from) page.album = to }
    }
    // It may have gone while another page was in front.
    onVisibleChanged: if (visible && album) Qt.callLater(renew)
    function renew() {
        if (moving >= 0) return // Once the song is put down.
        const now = look()
        if (!now.name) { if (visible && (mine || !library.looking)) leave(); return }
        const at = list.currentIndex
        it = now
        list.currentIndex = Math.max(0, Math.min(at, songs.length - 1))
        if (!songs.length) zone = "knobs"
    }

    onActiveFocusChanged: if (!activeFocus) press.letGo()
    Press { id: press; holds: page.zone === "list" && page.moving < 0; onHeld: page.held(); onPressed: if (page.moving >= 0) page.drop(); else if (page.zone === "knobs") { if (page.knobs[page.knob]) page.knobs[page.knob].run() } else page.play(list.currentIndex, false) }
    Keys.onPressed: event => {
        const key = event.key
        event.accepted = true
        if (moving >= 0) {
            if (key === Qt.Key_Up) shift(-1)
            else if (key === Qt.Key_Down) shift(1)
            else if (press.isBack(key)) { if (!event.isAutoRepeat) drop() }
            else if (key !== backward && key !== forward) { event.accepted = false; press.keyDown(event) }
        }
        else if (press.isBack(key)) { if (!event.isAutoRepeat) leave() }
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
    Keys.onReleased: event => press.keyUp(event)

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
        Words { width: parent.width; color: Look.dim; font.pixelSize: 28 * Look.u; text: [page.it.by, page.it.year, page.mine ? qsTr("Songs: %1").arg(Number(page.songs.length).toLocaleString(Qt.locale(), "f", 0)) : "", page.time(page.it.length || 0), page.it.place].filter(one => one).join(" · ") }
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
            return [page.moving >= 0 ? String(currentIndex + 1) : "", one.title, one.by, page.mine && !one.there ? qsTr("Not there now") : "", page.time(one.length)]
        }
        readonly property var spokenState: page.moving >= 0 ? [qsTr("Up and down move it, OK puts it down.")] : page.mine && !page.songs.length ? [nothing.text] : []
        focus: true
        anchors { left: head.left; right: head.right; top: head.bottom; topMargin: 30 * Look.u; bottom: parent.bottom }
        // Not the songs themselves: the list would go back to its start whenever one is moved or taken off.
        model: page.songs.length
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
            required property int index
            readonly property var song: page.songs[index] || {}
            readonly property bool missing: page.mine && !song.there
            readonly property bool chosen: page.zone === "list" && ListView.isCurrentItem && page.activeFocus
            readonly property bool on: radio.now.state !== "" && !!song.id && radio.now.id === song.id
            readonly property color ink: chosen ? Look.onLight : Look.text
            width: ListView.view.width
            height: 74 * Look.u
            radius: Look.corner
            color: chosen ? Look.text : "transparent"
            border { width: chosen && page.moving >= 0 ? 5 * Look.u : 0; color: Look.accent }
            Accessible.role: Accessible.Button
            Accessible.name: song.title || ""
            Accessible.focused: chosen
            Words { id: number; visible: !line.on; anchors { left: parent.left; leftMargin: 22 * Look.u; verticalCenter: parent.verticalCenter } width: 56 * Look.u; color: line.chosen ? line.ink : Look.dim; text: page.mine ? line.index + 1 : line.song.number || "" }
            Sign { visible: line.on; anchors { left: number.left; verticalCenter: parent.verticalCenter } name: "sound"; size: 32 * Look.u; colour: line.chosen ? line.ink : Look.accent }
            Column {
                anchors { left: number.right; leftMargin: 12 * Look.u; right: lasts.left; rightMargin: 24 * Look.u; verticalCenter: parent.verticalCenter }
                Words { width: parent.width; text: line.song.title || ""; color: line.missing && !line.chosen ? Look.dim : line.ink; font { pixelSize: 27 * Look.u; weight: Font.DemiBold } }
                Words { width: parent.width; visible: text !== ""; text: line.missing ? qsTr("Not there now") : line.song.by || ""; color: line.chosen ? line.ink : Look.dim; font.pixelSize: 24 * Look.u }
            }
            Words { id: lasts; anchors { right: parent.right; rightMargin: 22 * Look.u; verticalCenter: parent.verticalCenter } color: line.chosen ? line.ink : Look.dim; text: page.time(line.song.length || 0); font.pixelSize: 24 * Look.u }
            TapHandler { onTapped: { if (page.moving >= 0) return; page.zone = "list"; list.currentIndex = line.index; page.play(line.index, false) } }
        }
    }
    Words {
        id: nothing
        visible: page.mine && !page.songs.length
        anchors { left: list.left; right: list.right; top: list.top; topMargin: 20 * Look.u }
        text: qsTr("Nothing in it yet. Hold OK on an album or a song, and it can go in here.")
        wrapMode: Text.Wrap
        color: Look.dim
        font.pixelSize: 28 * Look.u
    }
}
