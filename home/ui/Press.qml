// OK on a remote, pressed or held, and the key for more. Whatever can be pressed has one, and
// hands it its keys.
import QtQuick

QtObject {
    id: press
    property bool holds: false
    signal pressed
    signal held
    property bool down: false
    readonly property Timer waiting: Timer {
        interval: 500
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
            waiting.restart()
        }
    }
    function keyUp(event) {
        if (!isOk(event.key) || event.isAutoRepeat) return
        event.accepted = true
        waiting.stop()
        // Only if it also went down here: the press that opened this page ends on it.
        if (down) { down = false; pressed() }
    }
    function letGo() { down = false; waiting.stop() }
}
