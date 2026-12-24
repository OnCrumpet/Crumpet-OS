// A remote that has to be paired cannot choose "pair a remote". So when nobody has pressed anything
// for a while on the first page, it says what to do. It ends with the first press.
//
// It does not pair one by itself: anyone near could offer a remote and steer the setup with it. A way
// to do that safely was tried and is not finished (pull request 41, commit 9d7cf52).
import QtQuick

QtObject {
    id: first
    /// The first page is open, on a device that is steered by a remote.
    property bool on: false
    /// Something is there that may steer.
    property bool plugged: false
    property bool touched: false
    property bool waited: false
    readonly property bool helping: on && !touched && !plugged && waited
    /// Which language the help is in. It takes turns, as nobody has chosen one yet.
    property int turn: 0

    readonly property Timer wait: Timer { interval: 15000; running: first.on && !first.touched; onTriggered: first.waited = true }
    readonly property Timer next: Timer { interval: 8000; repeat: true; running: first.helping; onTriggered: first.turn++ }
}
