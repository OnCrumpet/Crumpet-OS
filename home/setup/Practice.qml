// The last page's lesson: the buttons it tells about can be tried there and then, and each says that
// it was heard. Whoever has pressed one finds it again. Nobody has to, OK goes on at any time.
import QtQuick

QtObject {
    id: practice
    property bool on: false
    /// The TV's own remote may be in use. It has Home as a held Back.
    property bool tvRemote: false
    property bool pressed: false
    property bool held: false
    signal back

    onOnChanged: { pressed = held = false; letGo() }

    // As long as on the home screen itself: HomeButton in src/decide.h and Talk in src/cec.h.
    readonly property Timer home: Timer { interval: 500; onTriggered: practice.held = true }
    readonly property Timer longBack: Timer { interval: 900; onTriggered: practice.pressed = true }

    function homeButton(down) {
        if (!on) return
        if (down) { if (!home.running) home.start() }
        else if (home.running) { home.stop(); pressed = true }
    }
    function letGo() { home.stop(); longBack.stop() }

    /// Whether the key was for this and nothing else should hear it.
    function keyDown(event, isBack) {
        if (!on) return false
        if (event.key === Qt.Key_HomePage) { if (!event.isAutoRepeat) homeButton(true); return true }
        // The key with the logo is Home on a keyboard, and with the space bar the quick menu.
        if (event.key === Qt.Key_Meta || event.key === Qt.Key_Super_L) { if (!event.isAutoRepeat) pressed = true; return true }
        if (event.key === Qt.Key_Space && event.modifiers & Qt.MetaModifier) { held = true; return true }
        if (tvRemote && isBack) { if (!event.isAutoRepeat) longBack.restart(); return true }
        return false
    }
    function keyUp(event, isBack) {
        if (!on || event.isAutoRepeat) return false
        if (event.key === Qt.Key_HomePage) { homeButton(false); return true }
        // It is a short one after all.
        if (tvRemote && isBack) { if (longBack.running) { longBack.stop(); back() } return true }
        return false
    }
}
