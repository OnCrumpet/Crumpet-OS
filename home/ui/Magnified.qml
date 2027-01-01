// Where the magnifier looks. KWin enlarges what is around its pointer, so this moves that: on our own pages to
// what the remote is on, and in an app to where somebody looked last. "Look around" in the quick menu gives the
// arrows to this until OK or Back.
//
// The pointer is over this window then, which shows nothing. An app under it would otherwise think that
// somebody moves a mouse, and light up or start what is under it.
import QtQuick
import org.kde.layershell as LayerShell
import "aim.mjs" as Aim

Window {
    id: glass
    // Or KWin would bring the home screen up along with it.
    transientParent: null
    LayerShell.Window.scope: "crumpet-magnifier"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    color: "transparent"
    title: "Crumpet magnifier"
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true

    /// Our window that has the remote, or none.
    property var from: null
    /// One of ours lies over the app, which has the keys.
    property bool covered: false
    readonly property bool on: magnifier.level > 0
    readonly property real zoom: magnifier.zoom
    readonly property size whole: Qt.size(Screen.width, Screen.height)
    /// The middle of what is seen, and the part that is.
    property point at: Qt.point(whole.width / 2, whole.height / 2)
    readonly property var seen: Aim.part(Aim.within(at, whole, zoom), whole, zoom)
    /// The arrows move it over an app.
    property bool moving: false
    /// Somebody has a real mouse, or the arrows move a pointer in this app: KWin follows that by itself.
    property bool mouse: false
    visible: on && !mouse && !(pointer.on && !from)

    onAtChanged: if (visible) pointer.put(at.x, at.y)
    onVisibleChanged: if (visible) pointer.put(at.x, at.y)
    // Where somebody looked in each app that is open.
    property var places: ({})
    property string app: windows.front
    onAppChanged: if (!from) look()
    onFromChanged: { if (from) end(); mouse = false; look() }
    onOnChanged: { if (!on) { end(); mouse = false } else look() }
    onZoomChanged: look()

    function go(x, y, slowly) {
        const to = Aim.within({ x: x, y: y }, whole, zoom)
        if (Math.abs(to.x - goal.x) < 2 && Math.abs(to.y - goal.y) < 2 && (glide.running || Math.abs(to.x - at.x) < 2 && Math.abs(to.y - at.y) < 2)) return
        goal = Qt.point(to.x, to.y)
        glide.stop()
        if (!slowly || !Look.smooth) { at = goal; return }
        glide.from = at
        glide.to = goal
        glide.start()
    }
    property point goal: at
    property var last: null            // what the remote was on. With a mouse it stays there.
    PropertyAnimation { id: glide; target: glass; property: "at"; duration: Look.smooth; easing.type: Easing.OutCubic }

    function look() {
        // A pointer that moves would light the dark screen again.
        if (!on || keys.resting) return
        if (!from) {
            if (mouse) return
            const place = places[app] || { x: whole.width / 2, y: whole.height / 2 }
            go(place.x, place.y, true)
            return
        }
        const what = Aim.chosen(from.activeFocusItem)
        if (!what || mouse && what === last) return
        last = what
        mouse = false
        const corner = what.mapToItem(null, 0, 0), other = what.mapToItem(null, what.width, what.height)
        // Ours fill the screen, or hang in the middle of its upper edge.
        const beside = (whole.width - from.width) / 2
        const middle = Aim.middle({ x: Math.min(corner.x, other.x) + beside, y: corner.y, width: Math.abs(other.x - corner.x), height: other.y - corner.y }, whole, zoom, place.rightToLeft)
        go(middle.x, middle.y, true)
    }
    // A list moves under the remote, and nothing tells of all that could change a place.
    Timer { interval: 120; repeat: true; running: glass.on && glass.from !== null; onTriggered: glass.look() }

    function begin() {
        if (!on || from && !covered) return
        mouse = false
        giving.stop()
        moving = true
        arrows = []
        keys.take(glass)
        hand.forceActiveFocus()
    }
    /// Somebody else has the keys by now. Where nobody has, as at home, end() gives them back.
    function stop() { if (!moving) return; moving = false; arrows = []; glide.stop() }
    function end() { if (!moving) return; stop(); giving.restart() }
    // A little later, or the app would get the end of the press that ended this.
    Timer { id: giving; interval: 300; onTriggered: if (!glass.covered && !glass.moving) keys.take(null) }
    Connections { target: keys; function onRestingChanged() { if (keys.resting) glide.stop(); else glass.look() } }
    Connections { target: keys; function onTaken(whose) { if (whose !== glass) { giving.stop(); glass.stop() } } }

    property var arrows: []            // those that are down
    property real since: 0
    function by(x, y, slowly) {
        const from = glide.running ? goal : at
        go(from.x + x * seen.width, from.y + y * seen.height, slowly)
        places[app] = { x: goal.x, y: goal.y }
    }
    readonly property var ways: ({ [Qt.Key_Left]: [-1, 0], [Qt.Key_Right]: [1, 0], [Qt.Key_Up]: [0, -1], [Qt.Key_Down]: [0, 1] })
    // A press goes a quarter of what is seen, and one that is held goes on.
    Timer {
        interval: 16; repeat: true
        running: glass.moving && glass.arrows.length > 0
        property real last: 0
        onRunningChanged: last = 0
        onTriggered: {
            const now = Date.now(), time = last ? Math.min(now - last, 50) / 1000 : 0
            last = now
            if (now - glass.since < 350) return
            let x = 0, y = 0
            for (const key of glass.arrows) { x += glass.ways[key][0]; y += glass.ways[key][1] }
            glass.by(x * time * 0.8, y * time * 0.8, false)
        }
    }
    Press { id: press }
    Item {
        id: hand
        anchors.fill: parent
        focus: true
        Keys.onPressed: event => {
            event.accepted = true
            if (event.isAutoRepeat || !glass.moving) return
            const way = glass.ways[event.key]
            if (way) { glass.arrows = [...glass.arrows.filter(key => key !== event.key), event.key]; glass.since = Date.now(); glass.by(way[0] / 4, way[1] / 4, true) }
            else if (press.isOk(event.key) || press.isBack(event.key)) glass.end()
        }
        Keys.onReleased: event => { event.accepted = true; if (!event.isAutoRepeat) glass.arrows = glass.arrows.filter(key => key !== event.key) }
    }
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.BlankCursor
        // What was put there by this comes back a moment later, maybe after it has gone on.
        function far(mouse) { return Math.abs(mouse.x - glass.at.x) > glass.whole.width / 20 || Math.abs(mouse.y - glass.at.y) > glass.whole.height / 20 }
        onPositionChanged: mouse => { if (!glide.running && !glass.arrows.length && !settles.running && far(mouse)) glass.mouse = true }
        onPressed: glass.mouse = true
    }
    // One that came after this lies above it, and would show the pointer in the middle of its words.
    Item {
        parent: glass.from && glass.visible ? glass.from.contentItem : glass.contentItem
        anchors.fill: parent
        z: 1e6
        HoverHandler { cursorShape: Qt.BlankCursor }
    }
    Timer { id: settles; interval: 400 }
    onGoalChanged: settles.restart()

    // Enlarged with the rest, as far as there is room.
    Rectangle {
        readonly property real size: Math.min(1, 0.88 * glass.seen.width / (hint.implicitWidth + 56 * Look.u))
        visible: glass.moving
        x: glass.seen.x + (glass.seen.width - width) / 2
        y: glass.seen.y + glass.seen.height - height - 30 * Look.u * size
        width: (hint.implicitWidth + 56 * Look.u) * size
        height: 64 * Look.u * size
        radius: height / 2
        color: Look.contrast ? Look.panel : "#f0151a26"
        border { width: 1; color: Look.line }
        Words {
            id: hint
            anchors.centerIn: parent
            scale: parent.size
            text: qsTr("The arrows look around. %1 goes back to the app.").arg(pads.buttons.ok || qsTr("OK"))
            font { pixelSize: 26 * Look.u; weight: Font.DemiBold }
        }
    }
}
