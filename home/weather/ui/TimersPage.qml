// Timers: what runs, and a few lengths to start one with a single press.
import QtQuick
import "../ui"

FocusScope {
    id: page
    signal leave
    signal other
    signal ask(var what)
    readonly property var lengths: [1, 3, 5, 10, 15, 20, 30, 45, 60, 90, 120, 0]
    property int at: 3
    property int which: 0              // of those that run
    property bool above: false         // the remote is on what runs
    property real now: Date.now()
    Timer { interval: 250; running: page.visible && bells.timers.length > 0; repeat: true; triggeredOnStart: true; onTriggered: page.now = Date.now() }
    function enter() { above = false; body.forceActiveFocus() }
    Connections { target: bells; function onChanged() { page.now = Date.now(); page.which = Math.max(0, Math.min(page.which, bells.timers.length - 1)); if (!bells.timers.length) page.above = false } }

    Bell { id: bell }
    Press { id: press }
    readonly property int columns: Math.max(3, Math.min(6, Math.floor((width - 2 * Look.side + 20 * Look.u) / (270 * Look.u))))
    Item {
        id: body
        anchors.fill: parent
        focus: true
        readonly property var spoken: page.above ? [bell.lasts(bells.timers[page.which] ? bells.timers[page.which].seconds : 0), bell.leftInWords((bells.timers[page.which] || { ends: 0 }).ends - page.now)]
            : [page.lengths[page.at] ? bell.lasts(page.lengths[page.at] * 60) : qsTr("Another length")]
        readonly property var spokenTitle: page.above ? qsTr("Running now") : qsTr("Start a timer")
        Keys.onPressed: event => {
            const side = event.key === Qt.Key_Left ? -1 : event.key === Qt.Key_Right ? 1 : 0
            const by = place.rightToLeft ? -side : side
            if (by) {
                event.accepted = true
                if (page.above) page.which = Math.max(0, Math.min(bells.timers.length - 1, page.which + by))
                else page.at = Math.max(0, Math.min(page.lengths.length - 1, page.at + by))
            } else if (event.key === Qt.Key_Down) {
                event.accepted = true
                if (page.above) page.above = false
                else if (page.at + page.columns < page.lengths.length) page.at += page.columns
                else if (Math.floor(page.at / page.columns) < Math.floor((page.lengths.length - 1) / page.columns)) page.at = page.lengths.length - 1
            } else if (event.key === Qt.Key_Up) {
                event.accepted = true
                if (!page.above && page.at >= page.columns) page.at -= page.columns
                else if (!page.above && bells.timers.length) page.above = true
                else page.leave()
            } else if (press.isOk(event.key)) {
                event.accepted = true
                if (!event.isAutoRepeat) page.above ? page.options() : page.start()
            } else if (press.isBack(event.key) && !event.isAutoRepeat) {
                event.accepted = true
                page.leave()
            }
        }
    }
    function start() { if (lengths[at]) { bells.time(lengths[at] * 60); which = bells.timers.length } else other() }
    function options() {
        const timer = bells.timers[which]
        if (timer) ask({ title: qsTr("Timer for %1").arg(bell.lasts(timer.seconds)), choices: [{ label: qsTr("Let it run"), sign: "timer" }, { label: qsTr("End it"), sign: "close", run: () => bells.remove(timer.id) }] })
    }

    Flickable {
        id: view
        anchors.fill: parent
        interactive: false
        clip: true
        contentHeight: all.height + 40 * Look.u
        // With large letters the last row is below the screen.
        contentY: page.above ? 0 : Math.max(0, Math.min(contentHeight - height, grid.y + (Math.floor(page.at / page.columns) + 1) * (grid.cell + grid.spacing) - height + 40 * Look.u))
        Behavior on contentY { NumberAnimation { duration: Look.smooth } }
        Column {
            id: all
            x: Look.side
            width: view.width - 2 * Look.side
            spacing: 26 * Look.u
            Words { anchors.left: parent.left; visible: running.visible; text: qsTr("Running now"); color: Look.dim; font { pixelSize: 30 * Look.u; weight: Font.DemiBold } }
            ListView {
                id: running
                width: parent.width
                height: 210 * Look.u
                visible: bells.timers.length > 0
                orientation: ListView.Horizontal
                interactive: false
                keyNavigationEnabled: false
                spacing: 20 * Look.u
                clip: false
                model: bells.timers.length
                currentIndex: page.which
                highlightMoveDuration: Look.smooth
                delegate: Rectangle {
                    id: card
                    required property int index
                    readonly property var one: bells.timers[index] || ({ ends: 0, seconds: 1 })
                    readonly property bool chosen: page.above && body.activeFocus && index === page.which
                    readonly property real remains: Math.max(0, one.ends - page.now)
                    width: 430 * Look.u
                    height: running.height
                    radius: 24 * Look.u
                    color: chosen ? Look.text : Look.surface
                    border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                    Accessible.role: Accessible.Button
                    Accessible.name: big.text
                    TapHandler { onTapped: { body.forceActiveFocus(); page.above = true; page.which = card.index; page.options() } }
                    Column {
                        anchors { left: parent.left; right: parent.right; margins: 36 * Look.u; verticalCenter: parent.verticalCenter }
                        spacing: 10 * Look.u
                        Words { id: big; anchors.left: parent.left; text: bell.left(card.remains); color: card.chosen ? Look.onLight : Look.text; font { pixelSize: 78 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } } }
                        Words { anchors.left: parent.left; text: bell.lasts(card.one.seconds); color: card.chosen ? Look.onLight : Look.dim }
                        Rectangle {
                            width: parent.width; height: 10 * Look.u; radius: height / 2
                            color: card.chosen ? "#c4c9d4" : "#454c5c"
                            Rectangle { anchors.left: parent.left; width: parent.width * Math.min(1, card.remains / (card.one.seconds * 1000)); height: parent.height; radius: height / 2; color: Look.deepAccent }
                        }
                    }
                }
            }
            Words { anchors.left: parent.left; text: qsTr("Start a timer"); color: Look.dim; font { pixelSize: 30 * Look.u; weight: Font.DemiBold } }
            Grid {
                id: grid
                width: parent.width
                columns: page.columns
                spacing: 20 * Look.u
                readonly property real cell: 150 * Look.u
                Repeater {
                    model: page.lengths
                    Rectangle {
                        id: key
                        required property int modelData
                        required property int index
                        readonly property bool chosen: !page.above && body.activeFocus && index === page.at
                        width: (grid.width - (grid.columns - 1) * grid.spacing) / grid.columns
                        height: grid.cell
                        radius: 24 * Look.u
                        color: chosen ? Look.text : Look.plate
                        border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                        Behavior on color { ColorAnimation { duration: Look.quick } }
                        Accessible.role: Accessible.Button
                        Accessible.name: words.text
                        TapHandler { onTapped: { body.forceActiveFocus(); page.above = false; page.at = key.index; page.start() } }
                        Words {
                            id: words
                            anchors.centerIn: parent
                            width: Math.min(implicitWidth, parent.width - 24 * Look.u)
                            text: key.modelData ? bell.lasts(key.modelData * 60) : qsTr("Another length")
                            color: key.chosen ? Look.onLight : Look.text
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            font { pixelSize: 34 * Look.u; weight: Font.DemiBold }
                        }
                    }
                }
            }
            Words { width: parent.width; wrapMode: Text.Wrap; text: qsTr("It rings over whatever is open, also when this app is closed. Only a device that sleeps or is off stays silent, and so does a TV that is off."); color: Look.dim; font.pixelSize: 25 * Look.u }
        }
    }
}
