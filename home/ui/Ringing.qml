// A timer or an alarm over whatever is open. A film goes on under it. In the same place the sleep timer asks in its
// last minute whether somebody is still there.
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

    property bool closing: false       // it is the sleep timer that asks
    function look() {
        const bell = bells.ringing.length > 0
        if (bell) bells.shown()
        // A dark screen stays dark: nobody is there.
        const ends = !bell && bedtime.soon && (closing || !keys.resting), rings = bell || ends, other = ends !== closing
        closing = ends
        // An alarm in the last minute: what was about to be pressed is another button now.
        if (rings && open && other && !pinFirst) card.start()
        if (rings === open) return
        open = rings
        if (open) { giving.stop(); if (!pinFirst) keys.take(ringing); card.start() } else giving.restart()
    }
    Connections { target: bells; function onChanged() { ringing.look() } }
    Connections { target: bedtime; function onChanged() { ringing.look() } }
    // Somebody came back to a dark screen in the last minute.
    Connections { target: keys; function onRestingChanged() { ringing.look() } }
    Binding { target: bedtime; property: "waits"; value: bells.ringing.length > 0 }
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
        instead: !ringing.closing ? null : { sign: "sleep", what: qsTr("The TV turns off in a minute"),
            buttons: [{ label: qsTr("30 more minutes"), run: () => bedtime.set(30) }, { label: qsTr("Leave it on"), run: () => bedtime.set(0) }] }
        silent: ringing.closing ? "" : !sound.works || sound.muted || sound.volume === 0 ? qsTr("The sound is off") : ""
    }
}
