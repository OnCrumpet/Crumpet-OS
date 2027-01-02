// The first page: radio, podcasts or one's own music, and below them the kinds of radio, what was kept and what was played lately.
import QtQuick
import "../photos" as Photos
import "../ui"

FocusScope {
    id: page
    signal leave
    /// KIND as in radio.kinds, or "" for everything.
    signal openRadio(string kind)
    signal openMusic
    signal openPodcasts
    signal openShow(string feed)
    signal playing
    readonly property string spokenTitle: qsTr("Listen")
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: device.rightToLeft ? Qt.Key_Left : Qt.Key_Right
    readonly property int backward: device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
    readonly property real gap: 28 * Look.u
    readonly property real cell: (width - 2 * Look.side + gap) / 5
    readonly property var doors: [
        { sign: "globe", name: qsTr("Radio"), about: qsTr("Stations from your country and the whole world, over the internet"), colour: "#2f5f9e", run: () => page.openRadio("") },
        { sign: "microphone", name: qsTr("Podcasts"), about: qsTr("Shows to listen to whenever you like, with all their episodes"), colour: "#2e6e5a", run: () => page.openPodcasts() },
        { sign: "music", name: qsTr("Your music"), about: qsTr("From this device, a USB stick or a shared folder at home"), colour: "#8a4a78", run: () => page.openMusic() }
    ]
    readonly property var rows: [
        ...(radio.now.state ? [{ id: "now", list: [radio.now] }] : []),
        { id: "doors", list: doors },
        // Nothing is asked of the internet for these before one is chosen.
        { id: "kinds", title: qsTr("What do you want to hear?"), list: sorts },
        ...(radio.own.length ? [{ id: "own", title: qsTr("Your stations"), list: radio.own }] : []),
        ...(radio.shows.length ? [{ id: "shows", title: qsTr("Your podcasts"), list: radio.shows }] : []),
        ...(radio.lately.length ? [{ id: "lately", title: qsTr("Played lately"), list: radio.lately }] : [])
    ]
    // Apart from the rows, which are made anew with each song: a list that is new goes back to its start.
    readonly property var sorts: radio.kinds.map(kind => ({ id: kind, name: names.names[kind] }))
    property string row: "doors"
    // Whoever has listened before goes on with one press.
    Component.onCompleted: row = radio.own.length ? "own" : radio.shows.length ? "shows" : radio.lately.length ? "lately" : "doors"
    property var places: ({})           // in each row, where the remote was last
    readonly property int line: Math.max(0, rows.findIndex(one => one.id === row))
    readonly property int at: Math.max(0, Math.min((places[rows[line].id] || 0), rows[line].list.length - 1))
    readonly property var on: rows[line].list[at]
    Kinds { id: names }

    // A row can go while the remote is on it.
    onRowsChanged: if (!rows.some(one => one.id === row)) row = "doors"
    function go(to) { const all = Object.assign({}, places); all[rows[line].id] = to; places = all }
    function press_() {
        const id = rows[line].id
        if (id === "now") playing()
        else if (id === "doors") on.run()
        else if (id === "kinds") openRadio(on.id)
        else play(id, on)
    }
    function play(from, item) {
        if (item.kind === "show") { openShow(item.id); return }
        if (item.kind === "album") radio.playAlbum(item.id); else if (item.kind === "playlist") radio.playPlaylist(item.id); else if (item.kind === "episode") radio.playAgain(item.id); else radio.playStation(item.id, from)
        playing()
    }
    Press {
        id: press
        holds: ["own", "shows", "lately"].includes(page.rows[page.line].id)
        onPressed: page.press_()
        onHeld: {
            if (!page.on) return
            if (page.on.kind === "station") radio.keep(page.on.id, !radio.isOwn(page.on.id))
            else if (page.on.kind === "show") podcasts.keep(page.on.id, false)
        }
    }
    onActiveFocusChanged: if (!activeFocus) press.letGo()
    Keys.onPressed: event => {
        const key = event.key
        event.accepted = true
        if (press.isBack(key)) { if (!event.isAutoRepeat) leave() }
        else if (key === Qt.Key_Up) row = rows[Math.max(0, line - 1)].id
        else if (key === Qt.Key_Down) row = rows[Math.min(rows.length - 1, line + 1)].id
        else if (key === backward) go(Math.max(0, at - 1))
        else if (key === forward) go(Math.min(rows[line].list.length - 1, at + 1))
        else { event.accepted = false; press.keyDown(event) }
    }
    Keys.onReleased: event => press.keyUp(event)

    Item {
        id: inside
        focus: true
        /// For the voice: what the remote is on.
        readonly property var spoken: {
            const item = page.on || {}, id = page.rows[page.line].id
            return [id === "now" ? qsTr("Playing now") : "", item.name, id === "doors" ? item.about : id === "now" ? item.said || item.by : item.kind === "playlist" ? qsTr("Playlist") : names.about(item), id === "lately" && item.kind === "station" && radio.isOwn(item.id) ? qsTr("One of your stations") : ""]
        }
        readonly property string spokenTitle: page.rows[page.line].title || ""
        width: parent.width
        height: all.height
        /// So that the row with the remote is in view as a whole.
        readonly property real most: Math.max(0, all.height + 20 * Look.u - page.height)
        readonly property Item under: page.row === "own" ? own : page.row === "shows" ? shows : page.row === "lately" ? lately : null
        y: -Math.max(0, Math.min(most, under ? under.y + under.height + 20 * Look.u - page.height : 0))
        Behavior on y { NumberAnimation { duration: Look.smooth; easing.type: Easing.OutCubic } }

        Column {
            id: all
            x: Look.side
            width: parent.width - 2 * Look.side
            topPadding: 50 * Look.u
            Item {
                width: parent.width
                height: 124 * Look.u
                Words { anchors.left: parent.left; width: parent.width - (now.visible ? now.width + 40 * Look.u : 0); height: 74 * Look.u; verticalAlignment: Text.AlignVCenter; text: qsTr("Listen"); font { pixelSize: 60 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
                Photos.Knob {
                    id: now
                    visible: radio.now.state !== ""
                    anchors.right: parent.right
                    y: 6 * Look.u
                    sign: radio.now.state === "paused" ? "pause" : "sound"
                    // A long title is not to push the heading away.
                    text: { const name = radio.now.said || radio.now.name || ""; return name.length > 40 ? name.slice(0, 39) + "…" : name }
                    chosen: page.rows[page.line].id === "now" && page.activeFocus
                    onPressed: page.playing()
                }
            }
            Row {
                spacing: page.gap
                Repeater {
                    model: page.doors
                    Rectangle {
                        id: door
                        required property var modelData
                        required property int index
                        readonly property bool chosen: page.rows[page.line].id === "doors" && page.at === index && page.activeFocus
                        width: (all.width - 2 * page.gap) / 3
                        // Lower the more is below: only the last of two rows does not quite fit.
                        height: [580, 330, 220, 220][[own, shows, lately].filter(one => one.visible).length] * Look.u
                        radius: 28 * Look.u
                        color: Look.contrast ? "#000000" : modelData.colour
                        border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                        scale: chosen ? 1.02 : 1
                        z: chosen ? 1 : 0
                        Behavior on scale { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.name
                        Accessible.focused: chosen
                        Rectangle { anchors { fill: parent; margins: -8 * Look.u } radius: 35 * Look.u; color: "transparent"; border { width: 5 * Look.u; color: Look.text } visible: door.chosen }
                        Sign { id: drawn; anchors { left: parent.left; leftMargin: 32 * Look.u; verticalCenter: parent.verticalCenter } name: door.modelData.sign; size: 88 * Look.u; colour: "#ffffff" }
                        Column {
                            anchors { left: drawn.right; leftMargin: 28 * Look.u; right: parent.right; rightMargin: 26 * Look.u; verticalCenter: parent.verticalCenter }
                            spacing: 8 * Look.u
                            // Both of a fixed height: Arabic and Hindi letters would make the lines too tall for the door.
                            Words { width: parent.width; height: 60 * Look.u; verticalAlignment: Text.AlignVCenter; text: door.modelData.name; color: "#ffffff"; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 28 * Look.u; font { pixelSize: 46 * Look.u; weight: Font.Bold } }
                            Words { width: parent.width; text: door.modelData.about; color: "#e6ffffff"; wrapMode: Text.Wrap; maximumLineCount: Math.min(5, Math.floor((door.height - 92 * Look.u) / lineHeight)); lineHeightMode: Text.FixedHeight; lineHeight: 34 * Look.u; font.pixelSize: 26 * Look.u }
                        }
                        TapHandler { onTapped: { page.row = "doors"; page.go(door.index); door.modelData.run() } }
                    }
                }
            }
            Item {
                id: kinds
                readonly property var about: page.rows.find(one => one.id === "kinds")
                readonly property bool here: page.rows[page.line].id === "kinds"
                width: all.width
                height: 176 * Look.u
                Words { anchors.left: parent.left; y: 34 * Look.u; height: 44 * Look.u; verticalAlignment: Text.AlignVCenter; text: kinds.about.title; color: kinds.here ? Look.text : Look.dim; font { pixelSize: 30 * Look.u; weight: Font.DemiBold } }
                ListView {
                    y: 92 * Look.u
                    // As wide as the screen, as the rows below.
                    x: -Look.side
                    width: page.width
                    height: 68 * Look.u
                    leftMargin: Look.side
                    rightMargin: Look.side
                    spacing: 16 * Look.u
                    orientation: ListView.Horizontal
                    interactive: false
                    // All of them have their real width then, so that the row moves as far as it should.
                    cacheBuffer: 4 * width
                    model: page.sorts
                    currentIndex: page.places.kinds || 0
                    highlightMoveDuration: Look.smooth
                    highlightMoveVelocity: -1
                    highlightRangeMode: ListView.ApplyRange
                    preferredHighlightBegin: Look.side
                    preferredHighlightEnd: width - Look.side
                    delegate: Photos.Knob {
                        required property var modelData
                        required property int index
                        sign: modelData.id === "news" ? "people" : "music"
                        text: modelData.name
                        chosen: kinds.here && page.at === index && page.activeFocus
                        onPressed: { page.row = "kinds"; page.go(index); page.openRadio(modelData.id) }
                    }
                }
            }
            Line { id: own; name: "own" }
            Line { id: shows; name: "shows" }
            Line { id: lately; name: "lately" }
        }
    }

    component Line: Item {
        id: line
        property string name
        readonly property var about: page.rows.find(one => one.id === name) || null
        readonly property bool here: page.rows[page.line].id === name
        visible: !!about
        width: all.width
        height: visible ? 312 * Look.u : 0
        Words { anchors.left: parent.left; y: 34 * Look.u; height: 44 * Look.u; verticalAlignment: Text.AlignVCenter; text: line.about ? line.about.title : ""; color: line.here ? Look.text : Look.dim; font { pixelSize: 30 * Look.u; weight: Font.DemiBold } }
        ListView {
            id: list
            y: 92 * Look.u
            // As wide as the screen, so that what goes on at the side can be seen.
            x: -Look.side
            width: page.width
            height: parent.height - y
            leftMargin: Look.side
            rightMargin: Look.side
            orientation: ListView.Horizontal
            interactive: false
            model: line.name === "own" ? radio.own : line.name === "shows" ? radio.shows : radio.lately
            currentIndex: Math.min(count - 1, page.places[line.name] || 0)
            highlightMoveDuration: Look.smooth
            highlightMoveVelocity: -1
            highlightRangeMode: ListView.ApplyRange
            preferredHighlightBegin: Look.side
            preferredHighlightEnd: width - Look.side
            delegate: Item {
                id: one
                required property var modelData
                required property int index
                readonly property bool on: radio.now.state !== "" && (!!radio.now.station || !!radio.now.episode) && radio.now.id === modelData.id
                width: page.cell
                height: list.height
                z: card.z
                Card {
                    id: card
                    anchors.left: parent.left
                    width: page.cell - page.gap
                    tall: 150 * Look.u
                    item: one.modelData
                    about: one.modelData.kind === "playlist" ? qsTr("Playlist") : one.modelData.kind !== "station" ? one.modelData.about : names.about(one.modelData)
                    own: line.name === "lately" && one.modelData.kind === "station" && radio.own.some(station => station.id === one.modelData.id)
                    on: one.on
                    chosen: line.here && page.at === one.index && page.activeFocus
                    onPressed: { page.row = line.name; page.go(one.index); page.play(line.name, one.modelData) }
                }
            }
        }
    }
}
