// The page to practise Home on, and the help for a remote that is not paired yet, without either.
import QtQuick
import QtTest
import ".."

Item {
    id: top
    width: 100; height: 100
    // FirstRemote.qml finds this by its name, as it finds the real one in the setup.
    QtObject {
        id: bluetooth
        property bool able: true
        property bool on: false
        property string busy: ""
        property var devices: []
        property bool looking: false
        property var asked: []
        signal changed
        function turn(now) { on = now }
        function look(now) { looking = now }
        function connectTo(id) { busy = id; asked = asked.concat(id) }
    }
    Practice { id: practice; onBack: top.backs++ }
    property int backs: 0
    Component { id: first; FirstRemote {} }

    TestCase {
        name: "Practice"
        function key(key, more) { return Object.assign({ key: key, isAutoRepeat: false, modifiers: Qt.NoModifier }, more) }
        function init() { practice.on = false; practice.tvRemote = false; practice.on = true; top.backs = 0 }
        function test_aShortHomeIsNotAHeldOne() {
            verify(practice.keyDown(key(Qt.Key_HomePage), false))
            verify(practice.keyUp(key(Qt.Key_HomePage), false))
            verify(practice.pressed && !practice.held)
        }
        function test_heldHomeIsTheMenu() {
            practice.keyDown(key(Qt.Key_HomePage), false)
            practice.keyDown(key(Qt.Key_HomePage, { isAutoRepeat: true }), false)
            tryVerify(() => practice.held)
            practice.keyUp(key(Qt.Key_HomePage), false)
            verify(!practice.pressed)
        }
        function test_aControllerDoesTheSame() {
            practice.homeButton(true); practice.homeButton(false)
            verify(practice.pressed)
        }
        function test_aKeyboardHasTheLogo() {
            verify(practice.keyDown(key(Qt.Key_Meta), false))
            verify(practice.pressed && !practice.held)
            verify(practice.keyDown(key(Qt.Key_Space, { modifiers: Qt.MetaModifier }), false))
            verify(practice.held)
        }
        function test_okAndBackAreLeftAlone() {
            verify(!practice.keyDown(key(Qt.Key_Return), false))
            verify(!practice.keyDown(key(Qt.Key_Escape), true))
        }
        function test_onTheTvsRemoteHeldBackIsHome() {
            practice.tvRemote = true
            verify(practice.keyDown(key(Qt.Key_Escape), true))
            verify(practice.keyUp(key(Qt.Key_Escape), true))
            compare(top.backs, 1)
            practice.keyDown(key(Qt.Key_Escape), true)
            tryVerify(() => practice.pressed)
            practice.keyUp(key(Qt.Key_Escape), true)
            compare(top.backs, 1)
        }
        function test_onlyOnItsPage() {
            practice.on = false
            verify(!practice.keyDown(key(Qt.Key_HomePage), false))
            practice.homeButton(true); practice.homeButton(false)
            verify(!practice.pressed)
        }
    }
    TestCase {
        name: "FirstRemote"
        readonly property var remote: ({ id: "r", name: "A Remote", sign: "remote", paired: false, connected: false })
        readonly property var keyboard: ({ id: "k", name: "A Keyboard", sign: "keyboard", paired: false, connected: false })
        function init() { bluetooth.able = true; bluetooth.on = false; bluetooth.busy = ""; bluetooth.devices = []; bluetooth.asked = []; bluetooth.looking = false }
        function begin() {
            const made = createTemporaryObject(first, top)
            made.wait.interval = 10
            made.on = true
            return made
        }
        function see(devices) { bluetooth.devices = devices; bluetooth.changed() }
        function test_itHelpsWhenNobodyPresses() {
            const made = begin()
            see([remote])
            compare(bluetooth.asked, made.helping ? ["r"] : [])
            tryVerify(() => made.helping)
            verify(bluetooth.on && bluetooth.looking)
            see([keyboard, remote])
            compare(bluetooth.asked, ["r"])
            bluetooth.busy = ""
            see([Object.assign({}, remote, { paired: true, connected: true })])
            compare(made.found, "A Remote")
            compare(bluetooth.asked, ["r"])
        }
        function test_itLeavesKeyboardsAlone() {
            const made = begin()
            tryVerify(() => made.helping)
            see([keyboard])
            compare(bluetooth.asked, [])
        }
        function test_aPressEndsIt() {
            const made = begin()
            tryVerify(() => made.helping)
            made.touched = true
            verify(!made.helping && !bluetooth.looking)
            see([remote])
            compare(bluetooth.asked, [])
        }
        function test_oneThatRefusesIsNotAskedAtOnceAgain() {
            const made = begin()
            tryVerify(() => made.helping)
            see([remote])
            bluetooth.busy = ""
            see([remote])
            compare(bluetooth.asked, ["r"])
            made.again.triggered()
            compare(bluetooth.asked, ["r", "r"])
        }
        function test_withoutBluetoothItSaysNothing() {
            bluetooth.able = false
            const made = begin()
            tryVerify(() => made.waited)
            verify(!made.helping && !bluetooth.on)
        }
    }
}
