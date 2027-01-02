// The line at the top: the time, and how the phone is. Pulled down, it brings the shade.
import QtQuick
import org.kde.layershell as LayerShell
import "../ui"

Window {
    id: bar
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    property var news: []
    property bool quiet: false
    property var shade
    property var lesson                // while it is there, pulling this down is only practice
    property bool covered: false       // a dark page is over the light of the home screen
    // Or KWin would bring the home screen up along with it.
    transientParent: null
    LayerShell.Window.scope: "crumpet-bar"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: height
    title: "Crumpet bar"
    color: Look.ground
    width: screen.width
    height: { cutout.holes; return cutout.bar(Look.u) }
    // The camera looks through the screen here on many phones. What is written keeps clear of it.
    readonly property var middle: cutout.holes.find(h => Math.abs(h.x + h.width / 2 - width / 2) < width / 6) || null
    function aside(left) { return cutout.holes.filter(h => h !== middle && (h.x + h.width / 2 < width / 2) === left).reduce((most, h) => Math.max(most, (left ? h.x + h.width : width - h.x) + 8 * Look.u), 0) }
    readonly property real start: Math.max(22 * Look.u, aside(!place.rightToLeft))
    readonly property real end: Math.max(20 * Look.u, aside(place.rightToLeft))
    // For the time and the pictures beside it.
    readonly property real room: (middle ? place.rightToLeft ? width - middle.x - middle.width : middle.x : width - end - how.width) - start - 8 * Look.u
    visible: true

    Backdrop { whole: bar.screen.height; opacity: windows.atHome && !bar.covered ? 1 : 0; Behavior on opacity { NumberAnimation { duration: Look.smooth } } }
    Row {
        anchors { left: parent.left; leftMargin: bar.start; verticalCenter: parent.verticalCenter }
        spacing: 8 * Look.u
        Words { id: time; text: device.time; font { pixelSize: 14 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } } }
        Repeater {
            // One small picture for each app that said something.
            model: [...new Map(bar.news.map(n => [n.icon || n.entry, n])).values()].slice(0, Math.max(0, Math.min(4, Math.floor((bar.room - time.width) / (23 * Look.u)))))
            Image {
                required property var modelData
                anchors.verticalCenter: parent.verticalCenter
                width: 15 * Look.u; height: width
                sourceSize: Qt.size(Math.ceil(width * 3), Math.ceil(width * 3))
                source: Look.icon(modelData.icon)
            }
        }
    }
    Row {
        id: how
        anchors { right: parent.right; rightMargin: bar.end; verticalCenter: parent.verticalCenter }
        spacing: 7 * Look.u
        Sign { visible: bar.quiet; name: "bell-off"; size: 16 * Look.u; anchors.verticalCenter: parent.verticalCenter }
        Sign { visible: sound.muted; name: "silent"; size: 17 * Look.u; anchors.verticalCenter: parent.verticalCenter }
        Sign { visible: lights.torch; name: "torch"; size: 16 * Look.u; colour: Look.accent; anchors.verticalCenter: parent.verticalCenter }
        Sign {
            anchors.verticalCenter: parent.verticalCenter
            size: 18 * Look.u
            name: network.kind === "cable" ? "cable" : network.kind === "wifi" ? "wifi-" + (network.strength > 66 ? 3 : network.strength > 33 ? 2 : 1) : "offline"
            colour: network.kind === "none" ? Look.dim : Look.text
        }
        Charge { anchors.verticalCenter: parent.verticalCenter }
    }
    MouseArea {
        anchors.fill: parent
        property real from
        property real last
        property double when
        property real speed
        property bool moved
        onPressed: mouse => { from = last = mouse.y; when = Date.now(); speed = 0; moved = false }
        onPositionChanged: mouse => {
            const now = Date.now()
            if (now > when) speed = (mouse.y - last) * 1000 / (now - when)
            last = mouse.y; when = now
            if (Math.abs(mouse.y - from) > 8 * Look.u) moved = true
            if (moved && !bar.lesson?.visible) bar.shade.pull(mouse.y - from)
        }
        onReleased: {
            const now = Date.now() - when > 90 ? 0 : speed
            if (bar.lesson?.visible) bar.lesson.did(moved && bar.shade.stays((last - from) / (bar.screen.height * 0.55), now) ? "shade" : "stay")
            else if (moved) bar.shade.settle(now)
            else bar.shade.show()
        }
        onCanceled: bar.shade.settle(0)
    }
}
