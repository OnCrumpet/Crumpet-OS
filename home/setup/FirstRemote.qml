// A remote that has to be paired cannot choose "pair a remote". So when nobody has pressed anything
// for a while on the first page, it says how to pair one, and connects the one that is ready.
//
// Anyone near can offer a remote, and can type with it once it is connected. So what is connected
// here does nothing yet. It has to press arrows that only who sees this screen can know, and is
// forgotten if it does not. From before that until it is really gone, no key and no pointer gets
// past this, as nothing tells here which device a key came from. For the same reason this does not
// happen while something is plugged in that could press the arrows for it.
//
// It ends with the first press of something that already works: from then on the person chooses.
import QtQuick

QtObject {
    id: first
    /// The first page is open, on a device that is steered by a remote.
    property bool on: false
    onOnChanged: look()
    Component.onCompleted: look()
    /// Something is there that may steer. Then it is up to the person.
    property bool plugged: false
    property bool touched: false
    readonly property bool helping: on && !touched && !plugged && bluetooth.able && waited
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
    /// How many in a row had their turn and did not belong here. Someone who guesses gets only so many.
    property int strangers: 0

    /// Everyone who wants a turn, whose turn is next first. By the name anyone could be first for ever.
    property var queue: []
    property var refused: ({})
    /// The one that pressed the arrows.
    property string mine: ""
    /// Paired, but it never showed that it belongs here: just refused, or from before a power cut.
    /// It may call itself anything by now.
    property string stranger: ""
    property bool turnedOn: false

    readonly property bool locked: on && (candidate !== "" || stranger !== "" || grace.running)
    readonly property bool searching: helping && !candidate && !mine && !rest.running
    onSearchingChanged: bluetooth.look(searching)
    onHelpingChanged: {
        if (!helping) { if (candidate) drop(); turnBack(); return }
        if (bluetooth.on) return
        turnedOn = true
        bluetooth.turn(true)
    }
    onLockedChanged: if (!locked) turnBack()
    /// Nobody asked for Bluetooth, and nothing uses it. Turned off too early, it would forget nothing.
    function turnBack() {
        if (!turnedOn || helping || locked || found) return
        turnedOn = false
        bluetooth.turn(false)
    }

    /// Whether the key was for this, so that nothing else may hear it.
    function press(key, isBack, again) {
        // Also the last arrow, when it is held a little too long.
        if (again && !touched) return true
        if (!locked) { touched = true; return false }
        if (!candidate) return true
        // It can come from the remote itself, a moment before it counts as connected. If not, who
        // presses has something that works, and does not wait for this.
        if (!asking) { if (!early.running) early.start(); return true }
        if (isBack) { drop(); return true }
        // The arrows have just changed, and whoever presses still reads the old ones.
        if (slip.running) return true
        if (![Qt.Key_Left, Qt.Key_Right, Qt.Key_Up, Qt.Key_Down].includes(key)) return true
        if (key === order[right]) { right++; if (right === order.length) accept(); return true }
        if (++wrong === 3) { drop(); return true }
        slip.start()
        ask()
        return true
    }
    /// A mouse or a finger cannot press the arrows, and need not wait either.
    function point() {
        if (!locked) touched = true
        else if (asking) drop()
    }
    function ask() {
        const keys = [Qt.Key_Left, Qt.Key_Right, Qt.Key_Up, Qt.Key_Down], list = []
        // Never the same twice in a row: it would look like one.
        while (list.length < 6) {
            const key = keys[Math.floor(Math.random() * 4)]
            if (key !== list[list.length - 1]) list.push(key)
        }
        right = 0
        order = list
    }
    function accept() {
        mine = candidate
        found = name
        bluetooth.trust(mine)
        leave()
    }
    /// Nothing of it stays, also when it was half connected only.
    function drop() {
        const id = candidate
        refused[id] = true
        queue = queue.filter(one => one !== id).concat(id)
        if (asking && ++strangers === 5) { strangers = 0; rest.restart() }
        // What it still sends until it is gone.
        grace.restart()
        leave()
        bluetooth.forget(id)
        stranger = id
        look()
    }
    function leave() { order = []; wrong = right = 0; candidate = name = ""; early.stop(); slip.stop() }

    /// What to do about who is there now.
    function look() {
        if (!on) return
        const steers = bluetooth.devices.filter(one => one.sign === "remote" || one.sign === "controller")
        queue = queue.concat(steers.map(one => one.id).filter(id => !queue.includes(id)))
        const left = bluetooth.devices.find(one => one.paired && !one.trusted && one.id !== candidate && one.id !== mine)
        if (left && left.id !== stranger) bluetooth.forget(left.id)
        if (stranger && !left) grace.restart()
        stranger = left ? left.id : ""
        if (candidate) {
            const one = bluetooth.devices.find(one => one.id === candidate)
            if (!asking && one && one.connected && one.paired) ask()
            return
        }
        if (!searching || locked || bluetooth.busy) return
        // It got through this before a restart.
        const known = steers.find(one => one.connected && one.trusted)
        found = known ? known.name : ""
        if (known) return
        // A keyboard would want a code typed, and headphones steer nothing.
        const id = queue.find(id => !refused[id] && steers.some(one => one.id === id && !one.paired))
        if (!id) return
        candidate = id
        name = steers.find(one => one.id === id).name
        bluetooth.connectTo(id, false)
    }

    readonly property Timer wait: Timer { interval: 15000; running: first.on && !first.touched; onTriggered: first.waited = true }
    readonly property Timer next: Timer { interval: 6000; repeat: true; running: first.helping; onTriggered: first.turn++ }
    // It may only not have been ready yet. Everyone else had a turn by then.
    readonly property Timer again: Timer { interval: 20000; repeat: true; running: first.searching; onTriggered: { first.refused = {}; first.look() } }
    readonly property Timer rest: Timer { interval: 300000; onTriggered: Qt.callLater(first.look) }
    readonly property Timer grace: Timer { interval: 1000; onTriggered: Qt.callLater(first.look) }
    readonly property Timer slip: Timer { interval: 1200 }
    readonly property Timer early: Timer { interval: 4000; onTriggered: if (first.candidate && !first.asking) first.touched = true }
    // Long enough for every language to have its turn.
    readonly property Timer patience: Timer { interval: 100000; running: first.asking; onTriggered: first.drop() }
    // Connected, says Bluetooth, and then it is not in the list as that.
    readonly property Timer lost: Timer { interval: 5000; running: first.candidate !== "" && !first.asking && bluetooth.busy !== first.candidate; onTriggered: first.drop() }
    readonly property Connections news: Connections {
        target: bluetooth
        function onChanged() { first.look() }
        function onCouldNotConnect() { if (first.candidate && !first.asking) first.drop() }
    }
}
