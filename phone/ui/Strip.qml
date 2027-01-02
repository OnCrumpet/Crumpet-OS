// The line at the bottom that one swipes from: up leads home, up and resting to the open apps,
// sideways to the app before.
import QtQuick
import org.kde.layershell as LayerShell
import "../ui"

Window {
    id: strip
    property var switcher
    property var lesson                // while it is there, a swipe is only practice
    property bool covered: false       // a dark page is over the light of the home screen
    signal home
    transientParent: null
    LayerShell.Window.scope: "crumpet-strip"
    // Over the shade and the switcher as well, so that the way home is always the same.
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: height
    title: "Crumpet strip"
    color: "transparent"
    width: screen.width
    height: Math.round(22 * Look.u)
    visible: true

    Rectangle { anchors.fill: parent; color: Look.ground; opacity: strip.switcher.visible ? 0 : 1 }
    Backdrop { whole: strip.screen.height; from: whole - strip.height; opacity: windows.atHome && !strip.covered && !strip.switcher.visible ? 1 : 0; Behavior on opacity { NumberAnimation { duration: Look.smooth } } }
    Rectangle {
        anchors.centerIn: parent
        width: (finger.pressed ? 150 : 128) * Look.u
        height: 4.5 * Look.u
        radius: height / 2
        color: Look.text
        opacity: finger.pressed ? 1 : 0.75
        Behavior on width { NumberAnimation { duration: Look.quick } }
    }
    MouseArea {
        id: finger
        anchors.fill: parent
        // In the units of a phone 390 wide, which is what Swipe counts in.
        property point from
        property bool carries: false
        onPressed: mouse => { from = Qt.point(mouse.x, mouse.y); carries = false; touch.begin(mouse.x / Look.u, mouse.y / Look.u) }
        onPositionChanged: mouse => {
            touch.move(mouse.x / Look.u, mouse.y / Look.u)
            const x = mouse.x - from.x, y = from.y - mouse.y
            if (strip.lesson?.visible) return
            if (!carries && Math.hypot(x, y) > 7 * Look.u) { carries = true; strip.switcher.begin() }
            if (carries) strip.switcher.carry(x, Math.max(0, y))
        }
        onReleased: {
            const means = touch.end()
            if (carries) strip.switcher.end(means)
            else if (strip.lesson?.visible) { strip.lesson.did(means); return }
            if (means === "home") strip.home()
        }
        onCanceled: if (carries) strip.switcher.end("stay")
    }
}
