// What is shown for a moment at the top: what an app says, or how loud it is now.
import QtQuick
import org.kde.layershell as LayerShell
import "../ui"

Window {
    id: glance
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    property real above                // the bar
    property bool shadeOpen: false
    /// A call. It stays until someone takes it or it stops, also when all is quiet.
    property var ringing: null
    property var said: null
    readonly property var item: shadeOpen ? null : ringing || said
    signal answered(var item, string key)
    signal dropped(var item)
    transientParent: null
    LayerShell.Window.scope: "crumpet-glance"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.margins.top: Math.round(above + 4 * Look.u)
    title: "Crumpet glance"
    color: "transparent"
    width: Math.min(screen.width - 16 * Look.u, 460 * Look.u)
    height: Math.max(1, Math.ceil(item ? card.height : loud.height))
    visible: item !== null || loud.shown

    function say(what) { if (shadeOpen) return; loud.shown = false; said = what; reading.restart() }
    function withdraw(id) { if (said && said.id === id) said = null }
    onShadeOpenChanged: if (shadeOpen) { said = null; loud.shown = false }
    Timer { id: reading; interval: glance.said && glance.said.urgent ? 12000 : 5000; onTriggered: glance.said = null }
    Connections { target: sound; function onTurned() { if (glance.shadeOpen || glance.item) return; loud.shown = true; fades.restart() } }
    Timer { id: fades; interval: 1600; onTriggered: loud.shown = false }

    News {
        id: card
        visible: glance.item !== null
        width: parent.width
        pops: true
        item: glance.item || ({ answers: [] })
        onAnswered: key => { const it = glance.item; glance.said = null; if (it) glance.answered(it, key) }
        onDropped: { if (glance.ringing) glance.dropped(glance.ringing); else glance.said = null }
    }
    Slide {
        id: loud
        property bool shown: false
        visible: shown && glance.item === null
        anchors.horizontalCenter: parent.horizontalCenter
        width: 260 * Look.u; height: 48 * Look.u
        sign: sound.muted ? "silent" : "sound"
        off: sound.muted
        value: sound.volume
        onMoved: value => { sound.set(value); fades.restart() }
        onPressedSign: sound.mute()
    }
}
