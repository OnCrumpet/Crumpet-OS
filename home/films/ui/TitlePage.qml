// One film or series: its cover, what it is about, and what there is to play.
import QtQuick
import "../photos" as Photos
import "../ui"

FocusScope {
    id: page
    signal leave
    signal ask(var what)
    property string film: ""
    property var it: ({})
    property string zone: "knobs"       // or "list"
    property int knob: 0
    readonly property var pieces: it.pieces || []
    readonly property var next: pieces[it.next || 0] || ({})
    readonly property bool several: pieces.length > 1 || !!it.series
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: device.rightToLeft ? Qt.Key_Left : Qt.Key_Right
    readonly property int backward: device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
    readonly property var spokenTitle: [it.name || "", it.year || "", it.plot || ""]

    readonly property var knobs: [
        { sign: "begin", text: (next.at ? qsTr("Go on from %1").arg(next.at) : qsTr("Play")) + (it.series ? " · " + next.number : ""), run: () => library.play(page.film, page.it.next, false) },
        ...(next.at ? [{ sign: "restart", text: qsTr("From the beginning"), run: () => library.play(page.film, page.it.next, true) }] : []),
        ...(it.series ? [] : [it.whole ? { sign: "undo", text: qsTr("Not seen yet"), run: () => library.setSeen(page.film, -1, false) } : { sign: "check", text: qsTr("Mark as seen"), run: () => library.setSeen(page.film, -1, true) }])
    ]
    onKnobsChanged: knob = Math.max(0, Math.min(knob, knobs.length - 1))

    function enter(id) { film = id; it = library.title(id); zone = "knobs"; knob = 0; list.currentIndex = it.next || 0; Qt.callLater(show) }
    function show() { list.forceLayout(); list.positionViewAtIndex(list.currentIndex, ListView.Contain) }
    /// The player closed: with the piece that comes next.
    function after(piece) { knob = 0; if (pieces.length) { list.currentIndex = piece; Qt.callLater(show) } }
    function more(piece) {
        const one = pieces[piece]
        ask({ title: one.name, text: one.number || one.size, choices: [
            { label: one.at ? qsTr("Go on from %1").arg(one.at) : qsTr("Play"), sign: "begin", run: () => library.play(page.film, piece, false) },
            ...(one.at ? [{ label: qsTr("From the beginning"), sign: "restart", run: () => library.play(page.film, piece, true) }] : []),
            one.whole ? { label: qsTr("Not seen yet"), sign: "undo", run: () => library.setSeen(page.film, piece, false) } : { label: qsTr("Mark as seen"), sign: "check", run: () => library.setSeen(page.film, piece, true) }] })
    }
    Connections {
        target: library
        enabled: page.visible
        function onChanged() {
            const now = library.title(page.film)
            // Taken out, or its folder was closed. A film that plays from there says so itself.
            if (!now.name) { if (!library.looking) page.leave(); return }
            const at = list.currentIndex
            page.it = now
            list.currentIndex = Math.max(0, Math.min(at, page.pieces.length - 1))
            Qt.callLater(page.show)
        }
    }

    Press {
        id: press
        holds: true
        onPressed: if (page.zone === "knobs") { if (page.knobs[page.knob]) page.knobs[page.knob].run() } else library.play(page.film, list.currentIndex, false)
        onHeld: if (page.zone === "list") page.more(list.currentIndex)
    }
    onActiveFocusChanged: if (!activeFocus) press.letGo()
    Keys.onPressed: event => {
        const key = event.key
        event.accepted = true
        if (press.isBack(key)) { if (!event.isAutoRepeat) leave() }
        else if ([Qt.Key_MediaPlay, Qt.Key_MediaTogglePlayPause].includes(key)) { if (!event.isAutoRepeat) library.play(film, zone === "list" ? list.currentIndex : it.next, false) }
        else if (zone === "knobs") {
            if (key === backward) knob = Math.max(0, knob - 1)
            else if (key === forward) knob = Math.min(knobs.length - 1, knob + 1)
            else if (key === Qt.Key_Down) { if (several) zone = "list" }
            else if (key !== Qt.Key_Up) { event.accepted = false; press.keyDown(event) }
        }
        else if (key === Qt.Key_Up) { if (list.currentIndex > 0) list.currentIndex--; else zone = "knobs" }
        else if (key === Qt.Key_Down) list.currentIndex = Math.min(pieces.length - 1, list.currentIndex + 1)
        else if (key === Qt.Key_PageUp) list.currentIndex = Math.max(0, list.currentIndex - 5)
        else if (key === Qt.Key_PageDown) list.currentIndex = Math.min(pieces.length - 1, list.currentIndex + 5)
        else if (key === backward || key === forward) return
        else { event.accepted = false; press.keyDown(event) }
    }
    Keys.onReleased: event => press.keyUp(event)

    Cover {
        id: cover
        anchors { left: parent.left; leftMargin: Look.side; top: parent.top; topMargin: 96 * Look.u }
        width: 420 * Look.u
        height: width * 1.5
        plain: true
        item: page.it
    }
    Column {
        id: head
        anchors { left: cover.right; leftMargin: 64 * Look.u; right: parent.right; rightMargin: Look.side; top: cover.top }
        spacing: 18 * Look.u
        Words { width: parent.width; text: page.it.name || ""; wrapMode: Text.Wrap; maximumLineCount: 2; font { pixelSize: 56 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
        Words { width: parent.width; color: Look.dim; font.pixelSize: 26 * Look.u; text: [page.it.year, page.it.whole ? qsTr("Seen") : "", page.it.place].filter(one => one).join(" · ") }
        Words { width: parent.width; visible: text !== ""; text: page.it.plot || ""; wrapMode: Text.Wrap; maximumLineCount: page.several ? 3 : 9; lineHeight: 1.25; font.pixelSize: 27 * Look.u }
        Flow {
            width: parent.width
            spacing: 16 * Look.u
            topPadding: 10 * Look.u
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
        /// For the voice: a button, or the episode.
        readonly property var spoken: {
            if (page.zone === "knobs") return [(page.knobs[page.knob] || {}).text]
            const one = page.pieces[currentIndex] || {}
            return [one.number, one.name, one.whole ? qsTr("Seen") : one.at ? qsTr("Go on from %1").arg(one.at) : ""]
        }
        focus: true
        visible: page.several
        anchors { left: head.left; right: head.right; top: head.bottom; topMargin: 34 * Look.u; bottom: parent.bottom }
        model: page.pieces
        clip: true
        spacing: 10 * Look.u
        bottomMargin: 50 * Look.u
        keyNavigationEnabled: false
        highlightMoveDuration: Look.smooth
        highlightMoveVelocity: -1
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: height * 0.15
        preferredHighlightEnd: height * 0.85
        delegate: Item {
            id: line
            required property var modelData
            required property int index
            readonly property bool chosen: ListView.isCurrentItem && page.zone === "list" && page.activeFocus
            readonly property real above: modelData.head ? 62 * Look.u : 0
            width: list.width
            height: above + 124 * Look.u
            Accessible.role: Accessible.ListItem
            Accessible.name: [modelData.number, modelData.name].filter(one => one).join(", ")
            Accessible.focused: chosen
            Words { visible: !!line.modelData.head; anchors.left: parent.left; y: 10 * Look.u; text: line.modelData.head || ""; color: Look.dim; font { pixelSize: 28 * Look.u; weight: Font.DemiBold } }
            Rectangle {
                id: plate
                y: line.above
                width: parent.width
                height: 124 * Look.u
                radius: 16 * Look.u
                color: line.chosen ? Look.text : Look.plate
                border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                Cover { id: still; anchors { left: parent.left; leftMargin: 12 * Look.u; verticalCenter: parent.verticalCenter } width: 178 * Look.u; height: 100 * Look.u; item: line.modelData }
                Column {
                    anchors { left: still.right; leftMargin: 26 * Look.u; right: size.left; rightMargin: 26 * Look.u; verticalCenter: parent.verticalCenter }
                    spacing: 4 * Look.u
                    Words { width: parent.width; text: line.modelData.name; color: line.chosen ? Look.onLight : Look.text; font { pixelSize: 28 * Look.u; weight: Font.Medium } }
                    Words { width: parent.width; visible: text !== ""; text: line.modelData.number || ""; color: size.color; font.pixelSize: 23 * Look.u }
                }
                Words { id: size; anchors { right: parent.right; rightMargin: 26 * Look.u; verticalCenter: parent.verticalCenter } text: line.modelData.size; color: line.chosen ? (Look.contrast ? Look.onLight : "#474e5e") : Look.dim; font.pixelSize: 23 * Look.u }
            }
            TapHandler { onTapped: { list.currentIndex = line.index; page.zone = "list"; library.play(page.film, line.index, false) } }
        }
    }
}
