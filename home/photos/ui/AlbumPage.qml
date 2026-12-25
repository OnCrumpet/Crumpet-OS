// All photos of one album, month by month.
import QtQuick
import "../ui"

FocusScope {
    id: page
    signal opened(int index, bool playing)
    signal leave
    signal ask(var what)

    property int at: 0                  // the photo the remote is on
    property int knob: -1               // or the button above the grid, -1 for none
    property string stay: ""            // its path: the list can grow under the remote
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: device.rightToLeft ? Qt.Key_Left : Qt.Key_Right
    readonly property int backward: device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
    readonly property real gap: 14 * Look.u
    readonly property real cell: (width - 2 * Look.side - 4 * gap) / 5
    readonly property var knobs: [
        { sign: "begin", text: qsTr("Slideshow"), run: () => page.opened(0, true) },
        { sign: "calendar", text: qsTr("Go to a month"), run: () => page.askMonth() },
        { sign: library.oldestFirst ? "up" : "down", text: library.oldestFirst ? qsTr("Oldest first") : qsTr("Newest first"), run: () => { library.oldestFirst = !library.oldestFirst; page.knob = 2 } }
    ]

    function toStart() { at = 0; knob = -1; stay = "" }
    function goTo(index) {
        knob = -1
        at = Math.max(0, Math.min(index, library.count - 1))
        const photo = library.at(at)
        stay = photo.path || ""
        grid.reveal(library.rowOf(at))
    }
    function step(by) {
        const to = library.beside(at, by)
        if (to >= 0) goTo(to)
        else if (by < 0) { knob = 0; grid.scrollTo(0) }
    }
    function askMonth() {
        const list = library.months.map(month => ({ label: month.label, run: () => page.goTo(month.index) }))
        page.ask({ title: qsTr("Go to a month"), choices: list })
    }
    function choices() {
        const here = at
        page.ask({ title: library.at(here).when || library.title, choices: [
            { label: qsTr("Slideshow from here"), sign: "begin", run: () => page.opened(here, true) },
            { label: qsTr("Turn it"), sign: "turn", about: qsTr("Only how it is shown here. The file stays as it is."), run: () => { library.turn(here); page.changes++ } },
            { label: qsTr("Go to a month"), sign: "calendar", run: () => page.askMonth() }] })
    }
    property int changes: 0
    property bool held: false           // the key repeats

    Connections {
        target: library
        function onOpened() {
            const same = page.stay ? library.indexOf(page.stay) : -1
            const knob = page.knob
            if (library.count) page.goTo(same >= 0 ? same : 0)
            page.knob = knob
            if (knob >= 0) grid.scrollTo(0)
        }
    }

    Press { id: press; holds: true; onPressed: page.knob >= 0 ? page.knobs[page.knob].run() : library.count && page.opened(page.at, false); onHeld: if (library.count) page.choices() }
    onActiveFocusChanged: if (!activeFocus) press.letGo()
    Keys.onPressed: event => {
        event.accepted = true
        page.held = event.isAutoRepeat
        const key = event.key
        if (press.isBack(key)) { if (!event.isAutoRepeat) page.leave() }
        else if (!library.count) return
        else if ([Qt.Key_MediaPlay, Qt.Key_MediaTogglePlayPause].includes(key)) page.opened(page.knob >= 0 ? 0 : page.at, true)
        else if (page.knob >= 0 && key === page.backward) page.knob = Math.max(0, page.knob - 1)
        else if (page.knob >= 0 && key === page.forward) page.knob = Math.min(page.knobs.length - 1, page.knob + 1)
        else if (page.knob >= 0 && key === Qt.Key_Down) page.goTo(page.at)
        else if (page.knob >= 0 && key === Qt.Key_Up) return
        else if (key === page.backward) page.goTo(page.at - 1)
        else if (key === page.forward) page.goTo(page.at + 1)
        else if (key === Qt.Key_Up) page.step(-1)
        else if (key === Qt.Key_Down) page.step(1)
        else if (key === Qt.Key_PageUp) { for (let i = 0; i < 3 && page.knob < 0; i++) page.step(-1) }
        else if (key === Qt.Key_PageDown) { for (let i = 0; i < 3; i++) page.step(1) }
        else { event.accepted = false; press.keyDown(event) }
    }
    Keys.onReleased: event => press.keyUp(event)

    // Only as many rows as fill the screen are made, and used again further down. ListView does that
    // as well, but it guesses how long the list is, and with 20,000 photos it never came to rest.
    Flickable {
        id: grid
        readonly property real headHeight: 76 * Look.u
        readonly property real rowHeight: page.cell * 0.7 + page.gap
        readonly property real above: 210 * Look.u
        readonly property var end: page.changes, library.row(library.rows - 1)
        readonly property int pool: 16
        readonly property int from: Math.max(0, library.rowAt(contentY - above, headHeight, rowHeight) - 3)
        anchors { fill: parent; leftMargin: Look.side; rightMargin: Look.side }
        contentHeight: Math.max(height, (library.rows ? topOf(library.rows - 1, end.heads) + rowHeight : 0) + 80 * Look.u)
        function topOf(row, heads) { return above + heads * headHeight + (row - heads) * rowHeight }
        function scrollTo(y) {
            const to = Math.max(0, Math.min(y, contentHeight - height))
            move.stop()
            if (Math.abs(to - contentY) > 3 * height) { contentY = to; return }
            move.to = to
            move.start()
        }
        /// Moves only as far as it has to, so that this row and what is around it can be seen.
        function reveal(row) {
            const y = topOf(row, library.row(row).heads), now = move.running ? move.to : contentY
            scrollTo(Math.max(y + rowHeight - height * 0.75, Math.min(now, y - height * 0.25)))
        }
        NumberAnimation { id: move; target: grid; property: "contentY"; duration: page.held ? Look.quick / 2 : Look.smooth; easing.type: Easing.OutCubic }

        Column {
            anchors.left: parent.left
            y: 62 * Look.u
            width: parent.width - buttons.width - 40 * Look.u
            // Arabic letters are taller, and would come too close to the first month.
            Words { width: parent.width; height: 66 * Look.u; verticalAlignment: Text.AlignVCenter; text: library.title; font { pixelSize: 54 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
            Words { width: parent.width; height: 32 * Look.u; verticalAlignment: Text.AlignVCenter; text: Number(library.count).toLocaleString(Qt.locale(), "f", 0); color: Look.dim; font.pixelSize: 26 * Look.u }
        }
        Row {
            id: buttons
            anchors.right: parent.right
            y: 74 * Look.u
            spacing: 16 * Look.u
            Repeater {
                model: page.knobs
                Knob {
                    required property var modelData
                    required property int index
                    sign: modelData.sign
                    text: modelData.text
                    chosen: page.knob === index && page.activeFocus
                    onPressed: { page.knob = index; modelData.run() }
                }
            }
        }
        Repeater {
            model: grid.pool
            Item {
                id: row
                required property int index
                readonly property int number: grid.from + (index - grid.from % grid.pool + grid.pool) % grid.pool
                property int version: 0
                readonly property var content: version, library.row(number)
                readonly property bool head: !!content.head
                Connections { target: library; function onOpened() { row.version++ } }
                visible: content.count !== undefined
                y: visible ? grid.topOf(number, content.heads) : 0
                width: grid.width
                height: head ? grid.headHeight : grid.rowHeight
                Words { visible: row.head; anchors { left: parent.left; bottom: parent.bottom; bottomMargin: 16 * Look.u } text: row.content.head || ""; color: Look.dim; font { pixelSize: 30 * Look.u; weight: Font.DemiBold } }
                Repeater {
                    model: 5
                    Item {
                        id: cell
                        required property int index
                        readonly property int number: (row.content.first || 0) + index
                        readonly property var photo: page.changes, row.version, visible ? library.at(number) : ({})
                        readonly property bool chosen: page.at === number && page.knob < 0 && page.activeFocus
                        visible: index < (row.content.count || 0)
                        x: (device.rightToLeft ? 4 - index : index) * (page.cell + page.gap)
                        width: page.cell
                        height: page.cell * 0.7
                        Accessible.role: Accessible.Graphic
                        Accessible.name: (photo.video ? qsTr("Video") : qsTr("Photo")) + ", " + (photo.when || "")
                        Accessible.focused: chosen
                        Rectangle {
                            anchors { fill: parent; margins: -6 * Look.u }
                            radius: 8 * Look.u
                            color: "transparent"
                            border { width: 5 * Look.u; color: Look.text }
                            visible: cell.chosen
                        }
                        Picture { anchors.fill: parent; path: cell.photo.path || ""; video: cell.photo.video || false; turn: cell.photo.turn || 0; signSize: 34 * Look.u }
                        TapHandler { onTapped: { page.goTo(cell.number); page.opened(cell.number, false) } }
                    }
                }
            }
        }
    }
    Words { anchors.centerIn: parent; visible: library.count === 0; text: library.places.some(place => place.looking) ? qsTr("Looking for photos…") : qsTr("No photos here yet"); color: Look.dim; font.pixelSize: 36 * Look.u }
}
