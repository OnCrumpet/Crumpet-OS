// What is shown for a moment over everything and takes no keys: the volume, and what apps say.
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: notes
    // Or KWin would bring the home screen up along with it.
    transientParent: null
    LayerShell.Window.scope: "crumpet-notes"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    flags: Qt.WindowTransparentForInput
    color: "transparent"
    title: "Crumpet notes"
    width: 900 * Look.u
    height: 420 * Look.u
    visible: volume.shown || note !== null
    property var note: null
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    property var waiting: []
    property bool menuOpen: false      // it shows the volume itself

    /// With a topic it takes the place of what was said about that before. One that `stays` is about
    /// something that is still going on. It makes room for others and comes back after them. One that
    /// `waits` is for somebody who first looks around in an app that is new to them, and does the same.
    function say(what) {
        const others = waiting.filter(n => !what.topic || n.topic !== what.topic)
        if (!note || yields(note) || (what.topic && note.topic === what.topic)) {
            waiting = note && yields(note) && note.topic !== what.topic ? [...others, note] : others
            note = what
            reading.restart()
        } else waiting = [...others.filter(n => !yields(n)), what].slice(-5).concat(others.filter(yields))
    }
    function yields(one) { return one.stays || one.waits }
    function drop(topic) { waiting = waiting.filter(n => n.topic !== topic); if (note && note.topic === topic) next() }
    function next() { note = waiting.length ? waiting[0] : null; waiting = waiting.slice(1); if (note) reading.restart(); else reading.stop() }
    Timer { id: reading; interval: notes.note && notes.note.stays ? 60000 : notes.note && notes.note.waits ? 25000 : notes.note && notes.note.urgent ? 12000 : notes.note && notes.note.text ? 9000 : 6000; onTriggered: { if (notes.note.id) notices.gone(notes.note.id, false); notes.next() } }
    Connections {
        target: notices
        function onShown(id, icon, title, text, urgent) {
            const what = { id: id, icon: icon, title: title, text: text, urgent: urgent }
            // An app that says how far it is replaces what it said before.
            if (notes.note && notes.note.id === id) { notes.note = what; reading.restart() }
            else notes.say(what)
        }
        function onWithdrawn(id) {
            notes.waiting = notes.waiting.filter(n => n.id !== id)
            if (notes.note && notes.note.id === id) notes.next()
        }
    }
    Connections { target: sound; function onTurned() { if (notes.menuOpen) return; if (!volume.shown) volume.unseen = true; volume.shown = true; fades.restart() } }
    // From when it can be seen: over a film a slow device takes its time to draw it.
    onFrameSwapped: if (volume.shown && volume.unseen) { volume.unseen = false; fades.restart() }
    Timer { id: fades; interval: volume.unseen ? 6000 : 3000; onTriggered: volume.shown = false }

    Column {
        anchors { top: parent.top; topMargin: 48 * Look.u; horizontalCenter: parent.horizontalCenter }
        spacing: 20 * Look.u
        Rectangle {
            id: volume
            property bool shown: false
            property bool unseen: false
            visible: shown
            anchors.horizontalCenter: parent.horizontalCenter
            width: 520 * Look.u; height: 84 * Look.u; radius: height / 2
            color: Look.contrast ? Look.panel : "#f0151a26"
            border { width: 1; color: Look.line }
            Sign { id: ear; anchors { left: parent.left; leftMargin: 32 * Look.u; verticalCenter: parent.verticalCenter } name: sound.muted || !sound.works ? "silent" : "sound" }
            Rectangle {
                anchors { left: ear.right; leftMargin: 24 * Look.u; right: level.left; rightMargin: 24 * Look.u; verticalCenter: parent.verticalCenter }
                height: 12 * Look.u; radius: height / 2; color: "#454c5c"
                Rectangle {
                    width: parent.width * (sound.muted ? 0 : sound.volume / 100); height: parent.height; radius: height / 2; color: Look.accent
                    Behavior on width { NumberAnimation { duration: Look.quick } }
                }
            }
            Words { id: level; anchors { right: parent.right; rightMargin: 32 * Look.u; verticalCenter: parent.verticalCenter } width: 56 * Look.u; horizontalAlignment: Text.AlignRight; text: !sound.works ? "–" : sound.muted ? "0" : sound.volume; font { weight: Font.DemiBold; features: { "tnum": 1 } } }
        }
        Rectangle {
            visible: notes.note !== null
            anchors.horizontalCenter: parent.horizontalCenter
            width: 860 * Look.u; height: Math.max(112 * Look.u, said.height + 48 * Look.u); radius: 28 * Look.u
            color: Look.contrast ? Look.panel : "#f0151a26"
            border { width: 1; color: notes.note && notes.note.urgent ? Look.bad : Look.line }
            Image {
                id: who
                anchors { left: parent.left; leftMargin: 28 * Look.u; verticalCenter: parent.verticalCenter }
                width: 60 * Look.u; height: width
                sourceSize: Qt.size(Math.ceil(width), Math.ceil(width))
                source: notes.note ? Look.icon(notes.note.icon || "dialog-information") : ""
            }
            Column {
                id: said
                anchors { left: who.right; leftMargin: 26 * Look.u; right: parent.right; rightMargin: 32 * Look.u; verticalCenter: parent.verticalCenter }
                spacing: 4 * Look.u
                Words { width: parent.width; text: notes.note ? notes.note.title : ""; font { pixelSize: 28 * Look.u; weight: Font.DemiBold } }
                Words { width: parent.width; visible: text !== ""; text: notes.note && notes.note.text || ""; color: Look.dim; wrapMode: Text.Wrap; maximumLineCount: 5; font.pixelSize: 25 * Look.u }
            }
        }
    }
}
