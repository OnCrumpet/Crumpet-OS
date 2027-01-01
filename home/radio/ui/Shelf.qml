// A page with buttons at the top and a grid under them: of stations, or of albums.
import QtQuick
import "../photos" as Photos
import "../ui"

FocusScope {
    id: page
    signal leave
    signal chosen(var item)
    signal held(var item)
    property string title
    property string line                // under the title
    property var knobs: []              // { id, sign, text, run }
    property int count: 0
    property var item: index => ({})
    /// Where one was before the list changed, or -1.
    property var indexOf: id => -1
    property var about: item => item.about || ""
    property var marks: item => ({})    // { own, on }
    property var back: () => false      // whether Back did something here
    property real least: 380 * Look.u   // how wide a cell is at least
    property real shape: 0.5            // the height of a plate for its width
    property bool album: false
    property bool holds: false
    property string ownWords: qsTr("One of your stations")
    property string emptySign: "music"
    property string emptyTitle
    property string emptyText
    readonly property string spokenTitle: title

    property string zone: "grid"        // or "knobs"
    property int at: 0
    property int knob: 0
    property string stay: ""            // what the remote is on: the list grows under it
    property bool moved: false          // until then it is on the first one, whatever is found
    property bool quickly: false
    property bool byHand: false         // the person went to the buttons, and not the app
    property string button: ""          // which one that was: others can come before it
    property int version: 0
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: device.rightToLeft ? Qt.Key_Left : Qt.Key_Right
    readonly property int backward: device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
    readonly property real gap: 28 * Look.u
    readonly property int columns: Math.max(2, Math.floor((width - 2 * Look.side + gap) / (least + gap)))
    readonly property real cell: (width - 2 * Look.side + gap) / columns
    readonly property real tall: (cell - gap) * shape
    onKnobsChanged: {
        const same = byHand ? knobs.findIndex(one => one.id === button) : -1
        knob = Math.max(0, same >= 0 ? same : Math.min(knob, knobs.length - 1))
    }
    function goToKnob(index) { knob = Math.max(0, Math.min(knobs.length - 1, index)); to("knobs") }

    /// The page is opened anew.
    function enter() { moved = false; at = 0; stay = ""; knob = 0; byHand = false; zone = count ? "grid" : "knobs"; settle() }
    /// The list changed. Where the remote belongs now.
    function settle() {
        version++
        const same = stay && moved ? indexOf(stay) : -1
        at = Math.max(0, same >= 0 ? same : !moved ? 0 : Math.min(at, count - 1))
        if (!count) zone = "knobs"
        else if (zone === "knobs" && !byHand) zone = "grid"
        remember()
        Qt.callLater(reveal)
    }
    function remember() { if (zone === "grid") stay = item(at).id || "" }
    function to(where) { zone = where; byHand = where === "knobs"; if (byHand) button = (knobs[knob] || {}).id || ""; remember(); reveal() }
    function reveal() {
        let y = grid.start
        if (zone === "grid" && count) {
            const row = Math.floor(at / columns) * grid.cellHeight, now = move.running ? move.to : grid.contentY
            // The first row leaves what is above it in view.
            y = row === 0 ? grid.start : Math.max(row + grid.cellHeight - grid.height + 20 * Look.u, Math.min(now, row - 60 * Look.u))
        }
        y = Math.max(grid.start, Math.min(y, Math.max(grid.start, grid.start + grid.contentHeight - grid.height)))
        move.stop()
        if (Math.abs(y - grid.contentY) > 3 * grid.height || !page.visible) { grid.contentY = y; return }
        move.to = y
        move.start()
    }
    function goTo(index) { at = Math.max(0, Math.min(count - 1, index)); remember(); reveal() }
    function step(by) {
        const next = at + by * columns
        if (next < 0) { to("knobs"); return }
        // The last row can be shorter.
        if (next < count) goTo(next)
        else if (by > 0 && Math.floor(at / columns) < Math.floor((count - 1) / columns)) goTo(count - 1)
    }

    Press {
        id: press
        holds: page.holds && page.zone === "grid"
        onPressed: {
            if (page.zone === "knobs") { if (page.knobs[page.knob]) page.knobs[page.knob].run() }
            else if (page.count) page.chosen(page.item(page.at))
        }
        onHeld: if (page.zone === "grid" && page.count) page.held(page.item(page.at))
    }
    onActiveFocusChanged: if (!activeFocus) press.letGo()
    Keys.onPressed: event => {
        const key = event.key
        event.accepted = true
        quickly = event.isAutoRepeat
        if (press.isBack(key)) { if (!event.isAutoRepeat && !page.back()) leave(); return }
        moved = true
        if (zone === "knobs") {
            if (key === backward) goToKnob(knob - 1)
            else if (key === forward) goToKnob(knob + 1)
            else if (key === Qt.Key_Down) { if (count) to("grid") }
            else if (key !== Qt.Key_Up) { event.accepted = false; press.keyDown(event) }
        }
        else if (key === backward) goTo(at - 1)
        else if (key === forward) goTo(at + 1)
        else if (key === Qt.Key_Up) step(-1)
        else if (key === Qt.Key_Down) step(1)
        else if (key === Qt.Key_PageUp) goTo(at >= 2 * columns ? at - 2 * columns : at % columns)
        else if (key === Qt.Key_PageDown) goTo(at + 2 * columns)
        else { event.accepted = false; press.keyDown(event) }
    }
    Keys.onReleased: event => press.keyUp(event)

    GridView {
        id: grid
        /// For the voice: what the remote is on.
        readonly property var spoken: {
            page.version
            if (page.zone === "knobs") return [(page.knobs[page.knob] || {}).text]
            const item = page.item(page.at)
            return [item.name, page.about(item), page.marks(item).on ? qsTr("Playing now") : "", page.marks(item).own ? page.ownWords : ""]
        }
        /// What came of a choice at the top.
        readonly property var spokenState: page.count ? [page.line] : [page.emptyTitle, page.emptyText]
        readonly property real start: -headerItem.height
        onStartChanged: Qt.callLater(page.reveal)
        onHeightChanged: Qt.callLater(page.reveal)
        anchors { fill: parent; leftMargin: Look.side; rightMargin: Look.side - page.gap }
        focus: true
        interactive: false
        cellWidth: Math.floor(width / page.columns)
        cellHeight: page.tall + (page.album ? 118 : 78) * Look.u
        cacheBuffer: height / 2
        model: page.count
        highlightFollowsCurrentItem: false
        bottomMargin: 40 * Look.u
        NumberAnimation { id: move; target: grid; property: "contentY"; duration: page.quickly ? Look.quick / 2 : Look.smooth; easing.type: Easing.OutCubic }
        header: Item {
            width: grid.width
            height: 292 * Look.u
            Words { anchors.left: parent.left; y: 50 * Look.u; width: parent.width - page.gap; height: 74 * Look.u; verticalAlignment: Text.AlignVCenter; text: page.title; font { pixelSize: 60 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
            Words { anchors.left: parent.left; y: 126 * Look.u; width: parent.width - page.gap; height: 40 * Look.u; verticalAlignment: Text.AlignVCenter; color: Look.dim; font.pixelSize: 28 * Look.u; text: page.line }
            // With large text and long words there is more than fits, and it moves along. A list view would go back to
            // its start whenever a button changes.
            Item {
                id: strip
                y: 186 * Look.u
                // As wide as the screen. The grid is wider than what it shows by one gap, at the end of a line.
                x: (device.rightToLeft ? page.gap : 0) - Look.side
                width: page.width
                height: 68 * Look.u
                readonly property real room: width - 2 * Look.side
                readonly property Item on: buttons.count > page.knob ? buttons.itemAt(page.knob) : null
                /// How far the end of that one is from the start of the row.
                readonly property real end: !on ? 0 : device.rightToLeft ? row.width - on.x : on.x + on.width
                readonly property real along: page.zone === "knobs" ? Math.max(0, end - room) : 0
                Row {
                    id: row
                    x: device.rightToLeft ? strip.width - Look.side - width + strip.along : Look.side - strip.along
                    Behavior on x { enabled: page.zone === "knobs" && page.visible; NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }
                    spacing: 16 * Look.u
                    Repeater {
                        id: buttons
                        model: page.knobs.length
                        Photos.Knob {
                            required property int index
                            readonly property var about: page.knobs[index] || {}
                            sign: about.sign || ""
                            text: about.text || ""
                            chosen: page.zone === "knobs" && page.knob === index && page.activeFocus
                            onPressed: { const run = about.run; page.goToKnob(index); run() }
                        }
                    }
                }
            }
        }
        delegate: Item {
            id: one
            required property int index
            readonly property var item: { page.version; return page.item(index) }
            readonly property var marks: { page.version; return page.marks(item) }
            width: grid.cellWidth
            height: grid.cellHeight
            z: card.z
            Card {
                id: card
                anchors.left: parent.left
                width: page.cell - page.gap
                tall: page.tall
                item: one.item
                about: page.about(one.item)
                own: !!one.marks.own
                on: !!one.marks.on
                chosen: page.zone === "grid" && page.at === one.index && page.activeFocus
                onPressed: { page.moved = true; page.goTo(one.index); page.to("grid"); page.chosen(one.item) }
            }
        }
    }

    // Nothing here yet, or nothing that fits.
    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        // In the middle, but below the buttons also with large text.
        y: Math.max(290 * Look.u, (parent.height - height) / 2 + 60 * Look.u)
        width: 1100 * Look.u
        spacing: 26 * Look.u
        visible: page.count === 0
        Sign { anchors.horizontalCenter: parent.horizontalCenter; name: page.emptySign; size: 120 * Look.u; colour: Look.dim }
        Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: page.emptyTitle; font { pixelSize: 44 * Look.u; weight: Font.DemiBold } }
        Words { width: parent.width; visible: text !== ""; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; color: Look.dim; font.pixelSize: 28 * Look.u; text: page.emptyText }
    }
}
