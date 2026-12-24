// A timer or an alarm over whatever is open. A film goes on under it.
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: ringing
    // Or KWin would bring the home screen up along with it.
    transientParent: null
    LayerShell.Window.scope: "crumpet-ringing"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop
    // As with the quick menu: over an app the keys come from keys.take().
    LayerShell.Window.keyboardInteractivity: hasKeys && windows.works && windows.atHome ? LayerShell.Window.KeyboardInteractivityExclusive : LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    color: "transparent"
    title: "Crumpet ringing"
    width: card.width + 80 * Look.u
    height: card.height + 48 * Look.u
    visible: open
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    property bool open: false
    signal used                        // somebody pressed a button of it
    property bool pinFirst: false      // the page for the PIN has the keys as long as it is there
    readonly property bool hasKeys: open && !pinFirst
    onPinFirstChanged: if (open && !pinFirst) card.start()

    function look() {
        const rings = bells.ringing.length > 0
        if (rings) bells.shown()
        if (rings === open) return
        open = rings
        if (open) { giving.stop(); if (!pinFirst) keys.take(ringing); card.start() } else giving.restart()
    }
    Connections { target: bells; function onChanged() { ringing.look() } }
    Component.onCompleted: look()
    // A little later, or the app would get the end of the press that ended this.
    Timer { id: giving; interval: 300; onTriggered: if (!ringing.pinFirst) keys.take(null) }
    RingCard {
        id: card
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 48 * Look.u }
        focus: true
        shows: ringing.open
        waits: ringing.pinFirst
        onOver: ringing.used()
        silent: !sound.works || sound.muted || sound.volume === 0 ? qsTr("The sound is off") : ""
    }
}
