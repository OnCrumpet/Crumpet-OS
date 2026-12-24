// The page to practise Home on, and the help for a remote that is not paired yet, without either.
import QtQuick
import QtTest
import ".."

Item {
    id: top
    width: 100; height: 100
    Practice { id: practice }
    Component { id: first; FirstRemote {} }

    TestCase {
        name: "Practice"
        function key(key, more) { return Object.assign({ key: key, isAutoRepeat: false, modifiers: Qt.NoModifier }, more) }
        function init() { practice.on = false; practice.on = true }
        function test_aShortHomeIsNotAHeldOne() {
            verify(practice.keyDown(key(Qt.Key_HomePage)))
            verify(practice.keyUp(key(Qt.Key_HomePage)))
            verify(practice.pressed && !practice.held)
        }
        function test_heldHomeIsTheMenu() {
            practice.keyDown(key(Qt.Key_HomePage))
            practice.keyDown(key(Qt.Key_HomePage, { isAutoRepeat: true }))
            tryVerify(() => practice.held)
            practice.keyUp(key(Qt.Key_HomePage))
            verify(!practice.pressed)
        }
        function test_aControllerDoesTheSame() {
            practice.homeButton(true); practice.homeButton(false)
            verify(practice.pressed)
        }
        function test_aKeyboardHasTheLogo() {
            verify(practice.keyDown(key(Qt.Key_Meta)))
            verify(practice.pressed && !practice.held)
            verify(practice.keyDown(key(Qt.Key_Space, { modifiers: Qt.MetaModifier })))
            verify(practice.held)
        }
        function test_okAndBackAreLeftAlone() {
            verify(!practice.keyDown(key(Qt.Key_Return)))
            verify(!practice.keyDown(key(Qt.Key_Escape)))
        }
        function test_heldBackIsNotHomeHere() {
            verify(!practice.keyDown(key(Qt.Key_Escape)))
            verify(!practice.keyUp(key(Qt.Key_Escape)))
            wait(practice.home.interval * 2)
            verify(!practice.pressed && !practice.held)
        }
        function test_aControllerThatIsGoneHoldsNothing() {
            practice.homeButton(true)
            practice.letGo()
            wait(practice.home.interval * 2)
            verify(!practice.pressed && !practice.held)
        }
        function test_onlyOnItsPage() {
            practice.on = false
            verify(!practice.keyDown(key(Qt.Key_HomePage)))
            practice.homeButton(true); practice.homeButton(false)
            verify(!practice.pressed)
        }
    }
    TestCase {
        name: "FirstRemote"
        function test_itHelpsWhenNobodyPresses() {
            const made = createTemporaryObject(first, top, { on: true })
            made.wait.interval = made.next.interval = 10
            verify(!made.helping)
            tryVerify(() => made.helping)
            tryVerify(() => made.turn > 1)
            made.plugged = true
            verify(!made.helping)
            made.plugged = false
            verify(made.helping)
            made.touched = true
            verify(!made.helping)
        }
        function test_onlyOnTheFirstPage() {
            const made = createTemporaryObject(first, top)
            made.wait.interval = 10
            wait(100)
            verify(!made.waited && !made.helping)
        }
    }
}
