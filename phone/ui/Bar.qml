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
    height: Math.round(30 * Look.u)
    visible: true

    Backdrop { whole: bar.screen.height; opacity: windows.atHome && !bar.covered ? 1 : 0; Behavior on opacity { NumberAnimation { duration: Look.smooth } } }
    Row {
        anchors { left: parent.left; leftMargin: 22 * Look.u; verticalCenter: parent.verticalCenter }
        spacing: 8 * Look.u
        Words { text: device.time; font { pixelSize: 14 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } } }
        Repeater {
            // One small picture for each app that said something.
            model: [...new Map(bar.news.map(n => [n.icon || n.entry, n])).values()].slice(0, 4)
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
        anchors { right: parent.right; rightMargin: 20 * Look.u; verticalCenter: parent.verticalCenter }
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
            if (moved) bar.shade.pull(mouse.y - from)
        }
        onReleased: { if (moved) bar.shade.settle(Date.now() - when > 90 ? 0 : speed); else bar.shade.show() }
        onCanceled: bar.shade.settle(0)
    }
}
