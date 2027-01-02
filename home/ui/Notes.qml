// What is shown for a moment over everything and takes no keys: the volume, and what apps say.
import QtQuick
import org.kde.layershell as LayerShell
import "queue.mjs" as Queue

Window {
    id: notes
    // Or KWin would bring the home screen up along with it.
    transientParent: null
    LayerShell.Window.scope: "crumpet-notes"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: seen ? LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight : LayerShell.Window.AnchorTop
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    flags: Qt.WindowTransparentForInput
    color: "transparent"
    title: "Crumpet notes"
    width: 900 * Look.u
    height: 420 * Look.u
    visible: volume.shown || note !== null
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    /// The part of the screen that the magnifier shows, or null. What is said has to be in it, and no larger than that.
    property var seen: null
    property bool menuOpen: false      // it shows the volume itself
    property Inbox inbox: null         // keeps what apps say

    property var queue: Queue.none
    property var note: null
    // Only another note begins anew, not whatever changes behind it.
    function take(state) { queue = state; if (state.note === note) return; note = state.note; if (note) reading.restart(); else reading.stop() }
    /// Nobody uses an app or answers something.
    property bool calm: true
    // Some questions follow each other.
    Timer { interval: 1500; running: notes.calm && notes.queue.kept.length > 0; onTriggered: notes.take(Queue.calm(notes.queue, Date.now())) }
    function say(what) { take(Queue.say(queue, what, Date.now(), calm)) }
    function drop(topic) { take(Queue.drop(queue, one => one.topic === topic, Date.now())) }
    Timer { id: reading; interval: notes.note ? Queue.time(notes.note) : 0; onTriggered: { if (notes.note.id) notices.gone(notes.note.id, false); notes.take(Queue.next(notes.queue, Date.now())) } }
    Connections {
        target: notices
        function onShown(id, icon, title, text, urgent, answers, entry, rings, app, brief) {
            const what = { id: id, icon: icon, title: title, text: text, urgent: urgent, entry: entry, rings: rings, app: app, brief: brief }
            if (notes.inbox && !notes.inbox.take(what) && !(notes.note && notes.note.id === id)) {
                // Not before the app was told which number it has.
                Qt.callLater(() => notices.gone(id, false))
                return
            }
            // An app that says how far it is replaces what it said before.
            if (notes.note && notes.note.id === id) notes.take({ note: what, waiting: notes.queue.waiting, since: Date.now(), kept: notes.queue.kept })
            else notes.say(what)
        }
        function onWithdrawn(id) { if (notes.inbox) notes.inbox.withdraw(id); notes.take(Queue.drop(notes.queue, one => one.id === id, Date.now())) }
    }
    Connections {
        target: notes.inbox
        function onFilmChanged() {
            const held = notes.inbox.hold([notes.note, ...notes.queue.waiting, ...notes.queue.kept].filter(one => one))
            if (!held.length) return
            notes.take(Queue.drop(notes.queue, one => held.includes(one), Date.now()))
            for (const one of held) notices.gone(one.id, false)
        }
    }
    Connections { target: sound; function onTurned() { if (notes.menuOpen) return; if (!volume.shown) volume.unseen = true; volume.shown = true; fades.restart() } }
    // From when it can be seen: over a film a slow device takes its time to draw it.
    onFrameSwapped: if (volume.shown && volume.unseen) { volume.unseen = false; fades.restart() }
    Timer { id: fades; interval: volume.unseen ? 6000 : 3000; onTriggered: volume.shown = false }

    Column {
        readonly property real less: notes.seen ? Math.min(1, 0.92 * notes.seen.width / (900 * Look.u)) : 1
        x: (notes.seen ? notes.seen.x + notes.seen.width / 2 : notes.width / 2) - width / 2
        y: (notes.seen ? notes.seen.y : 0) + 48 * Look.u * less
        scale: less
        transformOrigin: Item.Top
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
