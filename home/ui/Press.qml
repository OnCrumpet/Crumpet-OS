// OK on a remote, pressed or held, and the key for more. Whatever can be pressed has one, and
// hands it its keys.
import QtQuick

QtObject {
    id: press
    property bool holds: false
    signal pressed
    signal held
    property bool down: false
    /// How long the key was really down, in milliseconds, or -1. When this program was busy, it reads the
    /// press late and the release right after it, and a held one would look short.
    property var wasDownFor: key => typeof keys === "undefined" ? -1 : keys.wasDownFor(key)
    readonly property Timer waiting: Timer {
        interval: 500
        onTriggered: press.sure.start()
    }
    // When this program was busy for longer than that, the release may be waiting to be read, and a short
    // press would count as a held one. So what is waiting is read first.
    readonly property Timer sure: Timer {
        interval: 30
        onTriggered: { press.down = false; press.held() }
    }

    function isOk(key) { return [Qt.Key_Return, Qt.Key_Enter, Qt.Key_Select, Qt.Key_Space].includes(key) }
    function isBack(key) { return [Qt.Key_Escape, Qt.Key_Back, Qt.Key_Backspace].includes(key) }

    function keyDown(event) {
        if (holds && event.key === Qt.Key_Menu) {
            event.accepted = true
            held()
        } else if (isOk(event.key)) {
            event.accepted = true
            if (event.isAutoRepeat) return
            if (!holds) { pressed(); return }
            down = true
            sure.stop()
            waiting.restart()
        }
    }
    function keyUp(event) {
        if (!isOk(event.key) || event.isAutoRepeat) return
        event.accepted = true
        waiting.stop()
        sure.stop()
        // Only if it also went down here: the press that opened this page ends on it.
        if (down) { down = false; if (holds && wasDownFor(event.key) >= waiting.interval) held(); else pressed() }
    }
    function letGo() { down = false; waiting.stop(); sure.stop() }
}
