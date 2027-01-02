// The open apps, as cards beside each other. The app under the finger becomes a card as it leaves
// the bottom, and from there goes home, stays among the others, or makes room for the next one.
import QtQuick
import org.kde.layershell as LayerShell
import "../ui"

Window {
    id: switcher
    signal home
    property real above                // how high the bar is, which is not part of the apps
    transientParent: null
    LayerShell.Window.scope: "crumpet-switcher"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    title: "Crumpet switcher"
    color: "transparent"
    visible: false

    property var line: []              // the windows, as they stood when the finger came
    property real at: 0                // which one is in the middle, also between two
    property real start: 0
    property real size: 1              // of the cards: 1 is as large as the screen
    property real rise: 0              // how far they were carried up
    property bool fromApp: false
    property bool chosen: false        // it stays open, to choose from
    property bool held: false
    property bool ready: false         // the picture of the app as it is now is there
    property string before: ""         // the picture there was
    property string then: ""           // what happens when the movement is over
    readonly property real cardSize: height > width ? 0.68 : 0.6
    readonly property int smooth: Look.smooth
    property double quickly: 0         // when one last went sideways

    Behavior on at { enabled: !switcher.held; NumberAnimation { duration: switcher.smooth; easing.type: Easing.OutCubic } }
    Behavior on size { enabled: !switcher.held; NumberAnimation { duration: switcher.smooth; easing.type: Easing.OutCubic } }
    Behavior on rise { enabled: !switcher.held; NumberAnimation { duration: switcher.smooth; easing.type: Easing.OutCubic } }

    function begin() {
        settle.stop(); gone.stop()
        held = true
        fromApp = !windows.atHome
        // Going sideways again and again walks along the same line. Otherwise the app one went
        // to would become the first, and the next push would lead back to where one came from.
        const same = fromApp && Date.now() - quickly < 2500 && line.length === windows.open.length
        if (!same) line = windows.open.map(o => o.window)
        start = at = fromApp ? Math.max(0, line.indexOf(windows.front)) : 0
        size = fromApp ? 1 : cardSize
        rise = 0
        chosen = false
        then = ""
        ready = !fromApp
        if (fromApp) { before = cardOf(windows.front).picture; windows.look(windows.front); late.restart() }
        visible = line.length > 0 || fromApp
    }
    function carry(x, y) {
        if (!visible) return
        held = true
        size = fromApp ? Math.max(0.5, 1 - y / (height * 0.95)) : cardSize
        rise = y * 0.55
        at = Math.max(-0.3, Math.min(line.length - 0.7, start + x / (width * size + 16 * Look.u)))
    }
    function end(means) {
        held = false
        if (!visible) return
        if (means === "older" || means === "newer") {
            const next = start + (means === "older" ? 1 : -1)
            if (fromApp && next >= 0 && next < line.length) { quickly = Date.now(); goTo(next); return }
            means = "stay"
        }
        if (means === "switcher" && line.length) { chosen = true; size = cardSize; rise = 0; at = Math.round(at); return }
        if (means === "stay" && fromApp) { size = 1; rise = 0; at = start; then = "hide"; settle.restart(); return }
        // Home. The page is under it at once, and the card goes up and away.
        gone.restart()
    }
    function goTo(index) {
        chosen = false
        at = index; size = 1; rise = 0
        then = line[index]
        settle.restart()
    }
    function hide() { visible = false; chosen = false; held = false }
    function closeCard(id) {
        windows.close(id)
        line = line.filter(w => w !== id)
        if (at > line.length - 1) at = Math.max(0, line.length - 1)
        if (!line.length) { hide(); home() }
    }
    Timer {
        id: settle
        interval: switcher.smooth + 20
        // The window first, and what covers it a moment later.
        onTriggered: { if (switcher.then !== "hide") windows.goTo(switcher.then); gone2.restart() }
    }
    Timer { id: gone2; interval: 90; onTriggered: switcher.hide() }
    Timer { id: late; interval: 160; onTriggered: switcher.ready = true }
    Connections {
        target: windows
        function onChanged() {
            if (!switcher.visible) return
            if (switcher.cardOf(windows.front).picture !== switcher.before) switcher.ready = true
            // An app that closed by itself.
            const there = switcher.line.filter(w => windows.open.some(o => o.window === w))
            if (there.length !== switcher.line.length && switcher.chosen) { switcher.line = there; if (!there.length) switcher.hide() }
        }
    }
    function cardOf(id) {
        const card = windows.open.find(o => o.window === id)
        return card || { name: "", icon: "", picture: "", colour: Look.surface }
    }
    SequentialAnimation {
        id: gone
        ParallelAnimation {
            NumberAnimation { target: row; property: "opacity"; to: 0; duration: switcher.smooth }
            NumberAnimation { target: row; property: "scale"; to: 0.55; duration: switcher.smooth; easing.type: Easing.OutCubic }
            NumberAnimation { target: back; property: "opacity"; to: 0; duration: switcher.smooth }
        }
        ScriptAction { script: switcher.hide() }
    }
    onVisibleChanged: if (visible) { row.opacity = 1; row.scale = 1; back.opacity = Qt.binding(() => switcher.ready ? 1 : 0) }

    Item {
        id: back
        anchors.fill: parent
        Backdrop { whole: switcher.height }
        Rectangle { anchors.fill: parent; color: "#400b0d12" }
    }
    // Along the line, with a push.
    MouseArea {
        anchors.fill: parent
        enabled: switcher.chosen
        onClicked: { switcher.home(); gone.restart() }
    }
    DragHandler {
        enabled: switcher.chosen
        target: null
        yAxis.enabled: false
        property real from
        onActiveChanged: {
            if (active) { from = switcher.at; switcher.held = true; return }
            switcher.held = false
            const pushed = switcher.at + centroid.velocity.x * 0.22 / (switcher.width * switcher.cardSize)
            switcher.at = Math.max(0, Math.min(switcher.line.length - 1, Math.round(pushed)))
        }
        onActiveTranslationChanged: if (active) switcher.at = Math.max(-0.4, Math.min(switcher.line.length - 0.6, from + activeTranslation.x / (switcher.width * switcher.size + 16 * Look.u)))
    }
    Item {
        id: row
        width: parent.width; height: parent.height
        opacity: 1
        Repeater {
            model: switcher.line.length
            Item {
                id: card
                required property int index
                readonly property string window: switcher.line[index] || ""
                readonly property var app: { windows.open; return switcher.cardOf(window) }
                readonly property real away: switcher.at - index
                property real up: 0
                visible: Math.abs(away) < 2.2 && window !== "" && (switcher.ready || !switcher.fromApp)
                width: row.width; height: row.height
                scale: switcher.size
                x: away * (row.width * switcher.size + 16 * Look.u)
                y: -switcher.rise - up
                opacity: 1 - up / (height * 0.7)
                Behavior on up { enabled: !pull.active; NumberAnimation { duration: Look.quick } }
                Rectangle {
                    anchors.fill: shot
                    visible: shot.status !== Image.Ready
                    radius: width / 18
                    color: card.app.colour || Look.surface
                }
                Image { id: shot; anchors { fill: parent; topMargin: switcher.above; bottomMargin: 22 * Look.u } source: card.app.picture || ""; cache: false; asynchronous: false
                    // It may be from before the phone was turned.
                    fillMode: Image.PreserveAspectCrop; verticalAlignment: Image.AlignTop }
                // Its icon and name, above it. They keep their size whatever the card does.
                Row {
                    readonly property real back: 1 / card.scale
                    anchors { horizontalCenter: parent.horizontalCenter; bottom: shot.top; bottomMargin: 12 * Look.u * back }
                    spacing: 9 * Look.u
                    scale: back
                    transformOrigin: Item.Bottom
                    opacity: switcher.chosen || !switcher.fromApp ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: Look.quick } }
                    Image { width: 28 * Look.u; height: width; sourceSize: Qt.size(96, 96); source: Look.icon(card.app.icon) }
                    Words { anchors.verticalCenter: parent.verticalCenter; text: card.app.name || ""; font { pixelSize: 15 * Look.u; weight: Font.DemiBold } }
                }
                TapHandler { enabled: switcher.chosen; onTapped: switcher.goTo(card.index) }
                DragHandler {
                    id: pull
                    enabled: switcher.chosen
                    target: null
                    xAxis.enabled: false
                    onActiveTranslationChanged: if (active) card.up = Math.max(0, -activeTranslation.y / card.scale)
                    onActiveChanged: if (!active) { if (card.up > card.height * 0.25 || centroid.velocity.y < -700) switcher.closeCard(card.window); card.up = 0 }
                }
                Accessible.role: Accessible.Button
                Accessible.name: card.app.name || ""
            }
        }
    }
    Rectangle {
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 46 * Look.u }
        visible: switcher.chosen && switcher.line.length > 0
        width: all.width + 44 * Look.u; height: 42 * Look.u; radius: height / 2
        color: "#1fffffff"
        Words { id: all; anchors.centerIn: parent; text: qsTr("Close all"); font { pixelSize: 15 * Look.u; weight: Font.Medium } }
        TapHandler { onTapped: { for (const w of switcher.line) windows.close(w); switcher.line = []; switcher.hide(); switcher.home() } }
    }
}
