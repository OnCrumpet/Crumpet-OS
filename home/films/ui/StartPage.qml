// All covers. Above them what was begun, and at the top the buttons.
import QtQuick
import "../photos" as Photos
import "../ui"

FocusScope {
    id: page
    signal opened(string id)
    signal leave
    signal ask(var what)
    signal askSearch

    property string zone: "grid"        // or "going", "knobs"
    property int at: 0
    property int going: 0
    property int knob: 0
    property string stay: ""            // the film the remote is on: the list grows under it
    property bool moved: false          // until then it is on the first one, whatever is found
    property bool held: false
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: device.rightToLeft ? Qt.Key_Left : Qt.Key_Right
    readonly property int backward: device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
    readonly property real gap: 28 * Look.u
    readonly property int columns: Math.max(3, Math.floor((width - 2 * Look.side + gap) / (230 * Look.u + gap)))
    readonly property real cell: (width - 2 * Look.side + gap) / columns
    readonly property real tall: (cell - gap) * 1.5
    // Not while somebody looks for something else.
    readonly property var begun: library.search === "" && library.kind === "all" ? library.going.slice(0, columns) : []
    readonly property string spokenTitle: qsTr("Films")
    readonly property var trouble: library.places.find(place => place.on && place.trouble !== "")

    readonly property var knobs: !library.any ? [
        ...(neighbour.files ? [{ id: "files", sign: "computer", text: qsTr("Open Files"), run: () => neighbour.openFiles() }] : []),
        ...(library.looking ? [] : [{ id: "again", sign: "restart", text: qsTr("Look again"), run: () => library.again() }])
    ] : [
        { id: "search", sign: "zoom", text: library.search ? "“" + library.search + "”" : qsTr("Search"), run: () => page.askSearch() },
        { id: "kind", sign: "film", text: page.kinds.find(one => one.id === library.kind)?.text || page.kinds[0].text, run: () => page.askKind() },
        { id: "order", sign: "down", text: page.orders.find(one => one.id === library.order)?.text || page.orders[0].text, run: () => page.askOrder() },
        { id: "places", sign: "folder", text: qsTr("Places"), run: () => page.askPlaces() }
    ]
    readonly property var kinds: [{ id: "all", text: qsTr("All") }, ...(library.both ? [{ id: "films", text: qsTr("Only films") }, { id: "series", text: qsTr("Only series") }] : []), { id: "new", text: qsTr("Not seen yet") }]
    readonly property var orders: [{ id: "name", text: qsTr("By name") }, { id: "added", text: qsTr("Newest here first") }, { id: "year", text: qsTr("By year") }]
    onKnobsChanged: knob = Math.max(0, Math.min(knob, knobs.length - 1))

    function askKind() { ask({ title: qsTr("Show"), choices: kinds.map(one => ({ label: one.text, kind: "choice", value: library.kind === one.id, run: () => library.kind = one.id })) }) }
    function askOrder() { ask({ title: qsTr("Order"), choices: orders.map(one => ({ label: one.text, kind: "choice", value: library.order === one.id, run: () => library.order = one.id })) }) }
    function askPlaces() {
        ask({ title: qsTr("Places"), text: qsTr("Films are looked for in these."), choices: [
            ...library.places.map(place => ({ label: place.name, sign: place.sign, kind: "switch", value: place.on, run: () => library.setPlace(place.id, !place.on),
                about: !place.on ? "" : place.password ? qsTr("It needs a password. Open it in Files, and let Files remember the password.") : place.trouble || (place.looking ? qsTr("Looking…") : Number(place.count).toLocaleString(Qt.locale(), "f", 0)) })),
            ...(neighbour.files ? [{ label: qsTr("Find a shared folder"), about: qsTr("Files opens. A folder that was opened there shows up here."), sign: "computer", kind: "go", run: () => neighbour.openFiles() }] : []),
            { label: qsTr("Look again"), sign: "restart", run: () => library.again() }] })
    }

    /// Where the remote belongs when what is on the screen changed.
    function settle() {
        const same = stay && moved ? library.indexOf(stay) : -1
        at = Math.max(0, same >= 0 ? same : !moved ? 0 : Math.min(at, library.count - 1))
        going = Math.max(0, Math.min(going, begun.length - 1))
        if (zone === "going" && !begun.length) zone = "grid"
        if (!moved && library.count) zone = begun.length ? "going" : "grid"
        if (zone === "grid" && !library.count) zone = "knobs"
        else if (zone === "knobs" && library.count && !byHand) zone = begun.length ? "going" : "grid"
        remember()
        Qt.callLater(reveal)
    }
    property bool byHand: false         // the person went to the buttons, and not the app
    property int version: 0
    Connections { target: library; function onChanged() { page.version++; page.settle() } }
    Component.onCompleted: settle()

    function remember() { stay = zone === "grid" ? library.at(at).id || "" : zone === "going" ? (begun[going] || {}).id || "" : stay }
    function to(where) { zone = where; byHand = where === "knobs"; remember(); reveal() }
    function reveal() {
        let y = grid.start
        if (zone === "grid" && library.count) {
            const row = Math.floor(at / columns) * grid.cellHeight, now = move.running ? move.to : grid.contentY
            // The first row leaves what is above it in view.
            y = row === 0 ? grid.start : Math.max(row + grid.cellHeight - grid.height + 20 * Look.u, Math.min(now, row - 60 * Look.u))
            if (row === 0 && grid.start + grid.height < grid.cellHeight) y = grid.cellHeight - grid.height
        }
        y = Math.max(grid.start, Math.min(y, Math.max(grid.start, grid.start + grid.contentHeight - grid.height)))
        move.stop()
        if (Math.abs(y - grid.contentY) > 3 * grid.height || !page.visible) { grid.contentY = y; return }
        move.to = y
        move.start()
    }
    function goTo(index) { at = Math.max(0, Math.min(library.count - 1, index)); remember(); reveal() }
    function step(by) {
        const next = at + by * columns
        if (next < 0) { to(begun.length ? "going" : "knobs"); going = Math.min(at % columns, Math.max(0, begun.length - 1)); return }
        // The last row can be shorter.
        if (next < library.count) goTo(next)
        else if (by > 0 && Math.floor(at / columns) < Math.floor((library.count - 1) / columns)) goTo(library.count - 1)
    }

    Press {
        id: press
        onPressed: {
            if (page.zone === "knobs") { if (page.knobs[page.knob]) page.knobs[page.knob].run() }
            else { const item = page.zone === "going" ? page.begun[page.going] : library.at(page.at); if (item && item.id) page.opened(item.id) }
        }
    }
    Keys.onPressed: event => {
        const key = event.key
        event.accepted = true
        held = event.isAutoRepeat
        moved = true
        if (press.isBack(key)) {
            if (event.isAutoRepeat) return
            if (library.search) library.search = ""
            else leave()
        }
        else if (zone === "knobs") {
            if (key === backward) knob = Math.max(0, knob - 1)
            else if (key === forward) knob = Math.min(knobs.length - 1, knob + 1)
            else if (key === Qt.Key_Down) { if (begun.length) to("going"); else if (library.count) to("grid") }
            else if (key !== Qt.Key_Up) { event.accepted = false; press.keyDown(event) }
        } else if (zone === "going") {
            if (key === backward) { going = Math.max(0, going - 1); remember() }
            else if (key === forward) { going = Math.min(begun.length - 1, going + 1); remember() }
            else if (key === Qt.Key_Up) to("knobs")
            else if (key === Qt.Key_Down) { if (library.count) { at = Math.min(going, library.count - 1); to("grid") } }
            else { event.accepted = false; press.keyDown(event) }
        }
        else if (key === backward) goTo(at - 1)
        else if (key === forward) goTo(at + 1)
        else if (key === Qt.Key_Up) step(-1)
        else if (key === Qt.Key_Down) step(1)
        else if (key === Qt.Key_PageUp) goTo(at >= 2 * columns ? at - 2 * columns : at % columns)
        else if (key === Qt.Key_PageDown) goTo(at + 2 * columns)
        else { event.accepted = false; press.keyDown(event) }
    }

    component Card: Item {
        id: card
        property var item: ({})
        property bool chosen: false
        signal pressed
        width: page.cell - page.gap
        height: page.tall + 100 * Look.u
        z: chosen ? 1 : 0
        Accessible.role: Accessible.Button
        Accessible.name: [item.name, item.about, item.whole ? qsTr("Seen") : ""].filter(one => one).join(", ")
        Accessible.focused: chosen
        Cover { id: picture; width: parent.width; height: page.tall; item: card.item; chosen: card.chosen }
        Column {
            anchors { top: picture.bottom; topMargin: 18 * Look.u }
            width: parent.width
            Words { width: parent.width; height: 32 * Look.u; verticalAlignment: Text.AlignVCenter; text: card.item.name || ""; color: card.chosen ? Look.text : Look.dim; font { pixelSize: 25 * Look.u; weight: Font.DemiBold } }
            Words { width: parent.width; height: 28 * Look.u; verticalAlignment: Text.AlignVCenter; text: card.item.about || ""; color: Look.dim; font.pixelSize: 21 * Look.u }
        }
        TapHandler { onTapped: card.pressed() }
    }

    GridView {
        id: grid
        /// For the voice: what the remote is on.
        readonly property var spoken: {
            page.version
            if (page.zone === "knobs") return [(page.knobs[page.knob] || {}).text]
            const item = page.zone === "going" ? page.begun[page.going] || {} : library.at(page.at)
            return [item.name, item.series ? qsTr("Series") : "", item.about, item.whole ? qsTr("Seen") : ""]
        }
        readonly property real start: -headerItem.height
        onStartChanged: Qt.callLater(page.reveal)
        onHeightChanged: Qt.callLater(page.reveal)
        anchors { fill: parent; leftMargin: Look.side; rightMargin: Look.side - page.gap }
        focus: true
        interactive: false
        cellWidth: Math.floor(width / page.columns)
        cellHeight: page.tall + 118 * Look.u
        cacheBuffer: height / 2
        model: library.count
        highlightFollowsCurrentItem: false
        bottomMargin: 40 * Look.u
        NumberAnimation { id: move; target: grid; property: "contentY"; duration: page.held ? Look.quick / 2 : Look.smooth; easing.type: Easing.OutCubic }
        header: Item {
            width: grid.width
            height: 204 * Look.u + (page.begun.length ? page.tall + 228 * Look.u : 0)
            Words { anchors.left: parent.left; y: 56 * Look.u; width: parent.width - buttons.width - page.gap - 40 * Look.u; height: 74 * Look.u; verticalAlignment: Text.AlignVCenter; text: qsTr("Films"); font { pixelSize: 60 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
            Words {
                // Under the buttons, as what is wrong with a place needs the whole width.
                anchors.left: parent.left
                y: 138 * Look.u
                width: parent.width - page.gap
                height: 34 * Look.u
                verticalAlignment: Text.AlignVCenter
                color: Look.dim
                font.pixelSize: 24 * Look.u
                text: !library.any ? "" : library.looking ? qsTr("Looking for more…") : page.trouble ? page.trouble.name + ": " + (page.trouble.password ? qsTr("It needs a password. Open it in Files, and let Files remember the password.") : page.trouble.trouble) : Number(library.count).toLocaleString(Qt.locale(), "f", 0)
            }
            Row {
                id: buttons
                visible: library.any
                anchors { right: parent.right; rightMargin: page.gap }
                y: 66 * Look.u
                spacing: 16 * Look.u
                Repeater {
                    model: library.any ? page.knobs : []
                    Photos.Knob {
                        required property var modelData
                        required property int index
                        sign: modelData.sign
                        text: modelData.text
                        chosen: page.zone === "knobs" && page.knob === index && page.activeFocus
                        onPressed: { page.knob = index; page.to("knobs"); modelData.run() }
                    }
                }
            }
            Words { visible: page.begun.length > 0; anchors.left: parent.left; y: 188 * Look.u; height: 44 * Look.u; verticalAlignment: Text.AlignVCenter; text: qsTr("Go on watching"); color: page.zone === "going" ? Look.text : Look.dim; font { pixelSize: 30 * Look.u; weight: Font.DemiBold } }
            Row {
                anchors.left: parent.left
                y: 254 * Look.u
                Repeater {
                    model: page.begun
                    Item {
                        id: one
                        required property var modelData
                        required property int index
                        width: grid.cellWidth
                        height: 1
                        Card { anchors.left: parent.left; item: one.modelData; chosen: page.zone === "going" && page.going === one.index && page.activeFocus; onPressed: { page.going = one.index; page.to("going"); page.opened(one.modelData.id) } }
                    }
                }
            }
            Words { visible: page.begun.length > 0; anchors { left: parent.left; bottom: parent.bottom; bottomMargin: 20 * Look.u } text: qsTr("All"); color: page.zone === "grid" ? Look.text : Look.dim; font { pixelSize: 30 * Look.u; weight: Font.DemiBold } }
        }
        delegate: Item {
            id: cell
            required property int index
            readonly property var item: { page.version; return library.at(index) }
            width: grid.cellWidth
            height: grid.cellHeight
            z: card.z
            Card { id: card; anchors.left: parent.left; item: cell.item; chosen: page.zone === "grid" && page.at === cell.index && page.activeFocus; onPressed: { page.goTo(cell.index); page.to("grid"); page.opened(cell.item.id) } }
        }
    }

    // Nothing here yet, or nothing that fits.
    Column {
        anchors.centerIn: parent
        width: 1100 * Look.u
        spacing: 26 * Look.u
        visible: library.count === 0
        Sign { anchors.horizontalCenter: parent.horizontalCenter; name: "film"; size: 120 * Look.u; colour: Look.dim }
        Words {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: library.any ? qsTr("Nothing here fits") : library.looking ? qsTr("Looking for films…") : qsTr("No films here yet")
            font { pixelSize: 44 * Look.u; weight: Font.DemiBold }
        }
        Words {
            width: parent.width
            visible: text !== ""
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: Look.dim
            font.pixelSize: 28 * Look.u
            text: library.any ? (library.search ? qsTr("Back shows all of them again.") : "") : page.trouble ? page.trouble.name + ": " + (page.trouble.password ? qsTr("It needs a password. Open it in Files, and let Files remember the password.") : page.trouble.trouble)
                : qsTr("Your own films show up here with their covers: from Videos and Downloads on this device, from a USB stick, and from shared folders at home that were opened in Files.")
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 16 * Look.u
            visible: !library.any
            Repeater {
                model: library.any ? [] : page.knobs
                Photos.Knob {
                    required property var modelData
                    required property int index
                    sign: modelData.sign
                    text: modelData.text
                    chosen: page.zone === "knobs" && page.knob === index && page.activeFocus
                    onPressed: { page.knob = index; modelData.run() }
                }
            }
        }
    }
}
