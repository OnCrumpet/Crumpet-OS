// A remote that has to be paired cannot choose "pair a remote". So when nobody has pressed anything
// for a while on the first page, it says how to pair one, and connects the one that is ready.
//
// Anyone near can offer a remote, and can type with it once it is connected. So what is connected
// here does nothing yet. It has to press arrows that only who sees this screen can know, and is
// forgotten if it does not. Until then no key and no pointer gets past this.
//
// It ends with the first press of something that already works: from then on the person chooses.
import QtQuick

QtObject {
    id: first
    /// The first page is open, on a device that is steered by a remote.
    property bool on: false
    /// Something is there that may steer: then whoever is here needs this less.
    property bool plugged: false
    property bool touched: false
    readonly property bool helping: on && !touched && bluetooth.able && waited && cheats < 5
    property bool waited: false
    /// The name of the one that may steer from now on.
    property string found: ""
    /// Which language the help is in. It takes turns, as nobody has chosen one yet.
    property int turn: 0

    /// The one that is being connected, or has to show that it belongs here.
    property string candidate: ""
    property string name: ""
    /// The keys that it has to press, and how many of them it has.
    property var order: []
    property int right: 0
    readonly property bool asking: order.length > 0
    property int wrong: 0
    /// How many pressed wrong ones and nothing else. Someone who guesses gets only so many.
    property int cheats: 0

    property var refused: ({})
    property bool confirmed: false
    property bool turnedOn: false

    readonly property bool searching: helping && !candidate && !confirmed
    onSearchingChanged: bluetooth.look(searching)
    onHelpingChanged: {
        if (!helping || bluetooth.on) return
        turnedOn = true
        bluetooth.turn(true)
    }
    onOnChanged: if (!on) end()
    onTouchedChanged: if (touched) end()
    function end() {
        waited = false
        if (candidate) drop()
        // Nobody asked for it, and nothing uses it.
        if (turnedOn && !found) bluetooth.turn(false)
        turnedOn = false
    }

    /// Whether the key was for this, so that nothing else may hear it.
    function press(key, isBack, again) {
        // Also the last arrow, when it is held a little too long.
        if (again && !touched) return true
        if (!candidate) { touched = true; return false }
        // It can come from the remote itself, a moment before it counts as connected. If not, who
        // presses has something that works, and does not wait for this.
        if (!asking) { if (!early.running) early.start(); return true }
        if (isBack) { drop(); return true }
        if (![Qt.Key_Left, Qt.Key_Right, Qt.Key_Up, Qt.Key_Down].includes(key)) return true
        if (key === order[right]) { right++; if (right === order.length) accept(); return true }
        if (++wrong < 2) ask()
        else { cheats++; drop() }
        return true
    }
    function ask() {
        const keys = [Qt.Key_Left, Qt.Key_Right, Qt.Key_Up, Qt.Key_Down], list = []
        // Never the same twice in a row: it would look like one.
        while (list.length < 5) {
            const key = keys[Math.floor(Math.random() * 4)]
            if (key !== list[list.length - 1]) list.push(key)
        }
        right = 0
        order = list
    }
    function accept() {
        bluetooth.trust(candidate)
        found = name
        confirmed = true
        leave()
    }
    /// Nothing of it stays, also when it was half connected only.
    function drop() {
        const id = candidate
        refused[id] = true
        leave()
        bluetooth.forget(id)
        connectOne()
    }
    function leave() { order = []; wrong = right = 0; candidate = name = ""; early.stop() }

    function connectOne() {
        if (candidate) {
            const one = bluetooth.devices.find(one => one.id === candidate)
            if (!asking && one && one.connected && one.paired) ask()
            return
        }
        if (!helping || confirmed || bluetooth.busy) return
        const steers = bluetooth.devices.filter(one => one.sign === "remote" || one.sign === "controller")
        // From before a restart. One that was not confirmed then must not come back as if it had been.
        const known = steers.find(one => one.connected && one.trusted)
        found = known ? known.name : ""
        if (known) return
        const left = steers.find(one => one.paired && !one.trusted)
        if (left) bluetooth.forget(left.id)
        // A keyboard would want a code typed, and headphones steer nothing.
        const next = steers.find(one => !one.paired && !refused[one.id])
        if (!next) return
        candidate = next.id
        name = next.name
        bluetooth.connectTo(next.id, false)
    }

    readonly property Timer wait: Timer { interval: first.plugged ? 60000 : 15000; running: first.on && !first.touched; onTriggered: first.waited = true }
    readonly property Timer next: Timer { interval: 6000; repeat: true; running: first.helping; onTriggered: first.turn++ }
    // It may only not have been ready yet. Everyone else had a turn by then.
    readonly property Timer again: Timer { interval: 20000; repeat: true; running: first.searching; onTriggered: { first.refused = {}; first.connectOne() } }
    readonly property Timer early: Timer { interval: 4000; onTriggered: if (first.candidate && !first.asking) first.touched = true }
    readonly property Timer patience: Timer { interval: 60000; running: first.asking; onTriggered: first.drop() }
    // Connected, says Bluetooth, and then it is not in the list as that.
    readonly property Timer lost: Timer { interval: 5000; running: first.candidate !== "" && !first.asking && bluetooth.busy !== first.candidate; onTriggered: first.drop() }
    readonly property Connections news: Connections {
        target: bluetooth
        function onChanged() { first.connectOne() }
        function onCouldNotConnect() { if (first.candidate && !first.asking) first.drop() }
    }
}
