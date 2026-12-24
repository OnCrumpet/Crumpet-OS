// A remote that has to be paired cannot choose "pair a remote". So when nobody has pressed anything
// for a while on the first page, it says how to pair one, and connects the first that is ready.
// Only until the first press: from then on it is the person who chooses.
import QtQuick

QtObject {
    id: first
    /// The first page is open, on a device that is steered by a remote.
    property bool on: false
    property bool touched: false
    readonly property bool helping: on && !touched && bluetooth.able && waited
    property bool waited: false
    /// The one that has connected.
    property string found: ""
    /// Which language the help is in. It takes turns, as nobody has chosen one yet.
    property int turn: 0
    property var refused: ({})

    // What is connecting goes on: the first press may well come from it.
    onTouchedChanged: waited = false
    onHelpingChanged: {
        if (helping && !bluetooth.on) bluetooth.turn(true)
        bluetooth.look(helping)
    }

    function connectOne() {
        if (!helping || bluetooth.busy) return
        for (const one of bluetooth.devices)
            if (one.connected && one.paired && isRemote(one)) { found = one.name; return }
        found = ""
        // A keyboard would want a code typed, and headphones steer nothing.
        const next = bluetooth.devices.find(one => isRemote(one) && !refused[one.id])
        if (next) { refused[next.id] = true; bluetooth.connectTo(next.id) }
    }
    function isRemote(one) { return one.sign === "remote" || one.sign === "controller" }

    readonly property Timer wait: Timer { interval: 15000; running: first.on && !first.touched; onTriggered: first.waited = true }
    readonly property Timer next: Timer { interval: 6000; repeat: true; running: first.helping; onTriggered: first.turn++ }
    // It may only not have been ready yet.
    readonly property Timer again: Timer { interval: 20000; repeat: true; running: first.helping; onTriggered: { first.refused = {}; first.connectOne() } }
    readonly property Connections news: Connections { target: bluetooth; function onChanged() { first.connectOne() } }
}
