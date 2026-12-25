// The guide: a line for each channel, and time runs along it. Left and right go from one programme to the
// next, up and down stay at the same time.
import QtQuick
import "../ui"

FocusScope {
    id: page
    signal leave
    signal watch(string id)
    signal ask(var what)
    readonly property int span: 2.5 * 3600
    readonly property int half: 1800
    readonly property string comma: device.rightToLeft ? "، " : ", "
    property real from: 0          // the time at the left edge
    property real time: 0          // where the remote is
    property int row: 0
    readonly property real present: { live.news; return Date.now() / 1000 }
    // Favourites first. The rest as they are numbered.
    readonly property var channels: [...live.channels.filter(one => one.favourite), ...live.channels.filter(one => !one.favourite)]
    readonly property real names: 330 * Look.u
    readonly property real perSecond: (width - 2 * Look.side - names) / span
    readonly property var chosen: { live.news; const channel = channels[row]; return channel ? at(channel.id, time) : null }
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true

    function at(id, time) {
        const some = live.guide(id, time, time + 1)
        if (some.length) return some[0]
        // A hole in the guide lasts until the next one, and is gone through by the half hour.
        const start = Math.floor(time / half) * half, next = live.guide(id, time, start + half), before = live.guide(id, start, time)
        return { start: before.length ? before[before.length - 1].end : start, end: next.length ? next[0].start : start + half, title: "", about: "" }
    }
    function open() {
        time = Date.now() / 1000
        from = Math.floor(time / half) * half
        const id = (live.channels[live.at] || {}).id
        row = Math.max(0, channels.findIndex(one => one.id === id))
        rows.positionViewAtIndex(row, ListView.Center)
    }
    function along(by) {
        const here = chosen, now = Date.now() / 1000
        if (!here) return
        const to = by > 0 ? here.end + 1 : here.start - 1
        // Nothing before what is on now, and two weeks at most.
        if (to < Math.floor(now / half) * half && here.start <= now || to > now + 14 * 86400) return
        const next = at(channels[row].id, to)
        time = Math.max(to < now && next.end > now ? now : next.start + 1, now)
        if (time >= from + span - half || time < from) from = Math.max(Math.floor(now / half) * half, Math.floor(time / half) * half - (by < 0 ? half : 0))
    }
    function down(by) { row = Math.max(0, Math.min(channels.length - 1, row + by)) }
    function press_() {
        const one = chosen, channel = channels[row], now = Date.now() / 1000
        if (!channel) return
        if (!one || !one.title || one.start <= now && one.end > now) { page.watch(channel.id); return }
        ask({ title: one.title, text: [live.day(one.start) + comma + live.clock(one.start) + " – " + live.clock(one.end) + " · " + channel.name, one.about.length > 400 ? one.about.slice(0, 400) + "…" : one.about].filter(text => text).join("\n"),
            choices: [{ label: qsTr("Back to the guide"), sign: "calendar" }, { label: qsTr("Watch %1 now").arg(channel.name), sign: "begin", run: () => page.watch(channel.id) }] })
    }
    // Left open, it moves along with the clock.
    onPresentChanged: if (visible && time < present && chosen && chosen.end < present) { time = present; from = Math.floor(present / half) * half }

    Press { id: press; onPressed: page.press_() }
    Keys.onPressed: event => {
        const key = event.key, forward = device.rightToLeft ? Qt.Key_Left : Qt.Key_Right, backward = device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
        event.accepted = true
        if (key === Qt.Key_Down) page.down(1)
        else if (key === Qt.Key_Up) page.down(-1)
        else if (key === Qt.Key_PageDown || key === Qt.Key_ChannelDown) page.down(6)
        else if (key === Qt.Key_PageUp || key === Qt.Key_ChannelUp) page.down(-6)
        else if (key === forward) page.along(1)
        else if (key === backward) page.along(-1)
        else if (press.isBack(key) || key === Qt.Key_Guide) { if (!event.isAutoRepeat) page.leave() }
        else { event.accepted = false; press.keyDown(event) }
    }

    // --- The programme that the remote is on. The picture is beside it.
    Column {
        anchors { left: parent.left; leftMargin: Look.side; top: parent.top; topMargin: 60 * Look.u }
        width: parent.width - 2 * Look.side - 540 * Look.u
        spacing: 12 * Look.u
        Words {
            text: page.chosen && page.channels[page.row] ? page.channels[page.row].name + " · " + live.day(page.time) + page.comma + live.clock(page.chosen.start) + " – " + live.clock(page.chosen.end) : ""
            width: parent.width
            color: Look.dim
        }
        Words { width: parent.width; text: page.chosen && page.chosen.title || qsTr("No information"); font { pixelSize: 46 * Look.u; weight: Font.Bold } wrapMode: Text.Wrap; maximumLineCount: 2; horizontalAlignment: Text.AlignLeft }
        Words { width: parent.width; text: page.chosen && page.chosen.about || ""; color: Look.dim; wrapMode: Text.Wrap; maximumLineCount: 3; horizontalAlignment: Text.AlignLeft }
    }

    // --- The times
    Item {
        id: times
        anchors { left: parent.left; right: parent.right; leftMargin: Look.side; rightMargin: Look.side }
        y: 370 * Look.u
        height: 44 * Look.u
        Words { anchors.left: parent.left; text: live.day(page.from); color: Look.text; font { pixelSize: 26 * Look.u; weight: Font.DemiBold } }
        Repeater {
            model: Math.floor(page.span / page.half)
            Words {
                required property int index
                readonly property real place: page.names + index * page.half * page.perSecond
                x: device.rightToLeft ? times.width - place - width : place
                text: { live.news; return live.clock(page.from + index * page.half) }
                color: Look.dim
                font { pixelSize: 26 * Look.u; features: { "tnum": 1 } }
            }
        }
    }
    // Now. The line runs behind the names, so each cell draws its own part of it.
    readonly property real nowAt: { const place = Look.side + names + (present - from) * perSecond; return device.rightToLeft ? width - place : place }
    Rectangle {
        visible: page.present >= page.from && page.present < page.from + page.span
        x: page.nowAt
        y: rows.y - 6 * Look.u
        width: 3 * Look.u
        height: Math.min(rows.height, rows.contentHeight) + 6 * Look.u
        color: Look.accent
    }
    ListView {
        id: rows
        anchors { left: parent.left; right: parent.right; top: times.bottom; bottom: parent.bottom; leftMargin: Look.side; rightMargin: Look.side; bottomMargin: 40 * Look.u }
        clip: true
        interactive: false
        model: page.channels
        currentIndex: page.row
        onModelChanged: currentIndex = Qt.binding(() => page.row)
        spacing: 8 * Look.u
        highlightMoveDuration: Look.smooth
        highlightMoveVelocity: -1
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: height * 0.2
        preferredHighlightEnd: height * 0.8
        delegate: Item {
            id: line
            required property var modelData
            required property int index
            width: rows.width
            height: 84 * Look.u
            Row {
                anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                spacing: 14 * Look.u
                Words { visible: text !== ""; width: 74 * Look.u; text: line.modelData.number; color: Look.accent; font { pixelSize: 26 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } } }
                Words { width: Math.min(implicitWidth, page.names - (line.modelData.favourite ? 150 : 110) * Look.u); text: line.modelData.name; color: page.row === line.index ? Look.text : Look.dim; font.weight: Font.DemiBold }
                Sign { visible: line.modelData.favourite; name: "heart"; size: 22 * Look.u; colour: Look.accent; anchors.verticalCenter: parent.verticalCenter }
            }
            Item {
                id: strip
                x: device.rightToLeft ? 0 : page.names
                width: parent.width - page.names
                height: parent.height
                clip: true
                readonly property var programmes: { live.news; return live.guide(line.modelData.id, page.from, page.from + page.span) }
                Rectangle { // where nothing is known
                    anchors { fill: parent; rightMargin: 6 * Look.u }
                    radius: 12 * Look.u
                    color: page.row === line.index && page.chosen && !page.chosen.title ? Look.text : "transparent"
                    border { width: 1; color: Look.line }
                    visible: strip.programmes.length === 0
                    Words { anchors { left: parent.left; leftMargin: 20 * Look.u; verticalCenter: parent.verticalCenter } text: qsTr("No information"); color: page.row === line.index ? Look.onLight : Look.dim }
                }
                Repeater {
                    model: strip.programmes
                    Rectangle {
                        id: cell
                        required property var modelData
                        readonly property real begin: Math.max(0, modelData.start - page.from) * page.perSecond
                        readonly property real until: Math.min(page.span, modelData.end - page.from) * page.perSecond
                        readonly property bool mine: page.row === line.index && page.time >= modelData.start && page.time < modelData.end
                        readonly property bool runs: modelData.start <= page.present && modelData.end > page.present
                        x: device.rightToLeft ? strip.width - until : begin
                        width: Math.max(4 * Look.u, until - begin - 6 * Look.u)
                        height: parent.height
                        radius: 12 * Look.u
                        color: mine ? Look.text : runs ? Look.surface : Look.plate
                        border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                        Accessible.role: Accessible.Cell
                        Accessible.name: modelData.title + ", " + line.modelData.name + ", " + live.clock(modelData.start)
                        Accessible.focused: mine
                        Rectangle { visible: cell.runs; x: page.nowAt - Look.side - strip.x - cell.x; width: 3 * Look.u; height: parent.height; color: Look.accent }
                        Words {
                            anchors { fill: parent; leftMargin: 18 * Look.u; rightMargin: 12 * Look.u }
                            visible: cell.width > 60 * Look.u
                            verticalAlignment: Text.AlignVCenter
                            horizontalAlignment: Text.AlignLeft
                            text: cell.modelData.title
                            color: cell.mine ? Look.onLight : Look.text
                        }
                        TapHandler { onTapped: { page.row = line.index; page.time = Math.max(cell.modelData.start + 1, Math.min(page.present, cell.modelData.end - 1)); page.press_() } }
                    }
                }
            }
        }
    }
}
