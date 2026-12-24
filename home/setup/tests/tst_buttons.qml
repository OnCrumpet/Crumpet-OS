// The page to practise Home on, and the help for a remote that is not paired yet, without either.
import QtQuick
import QtTest
import ".."

Item {
    id: top
    width: 100; height: 100
    // FirstRemote.qml finds this by its name, as it finds the real one in the setup.
    Bluetooth { id: bluetooth }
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
        readonly property var remote: ({ id: "r", name: "A Remote", sign: "remote", paired: false, trusted: false, connected: false })
        readonly property var other: ({ id: "a", name: "A Neighbour's", sign: "controller", paired: false, trusted: false, connected: false })
        readonly property var keyboard: ({ id: "k", name: "A Keyboard", sign: "keyboard", paired: false, trusted: false, connected: false })
        function init() { bluetooth.reset() }
        function begin(more) {
            const made = createTemporaryObject(first, top, more || {})
            made.wait.interval = 10
            made.on = true
            return made
        }
        function helping(more) { const made = begin(more); tryVerify(() => made.helping); return made }
        function connected(one) { return Object.assign({}, one, { paired: true, connected: true }) }
        /// Until it asks for the arrows.
        function asking() {
            const made = helping()
            bluetooth.see([remote])
            compare(bluetooth.asked, ["r"])
            verify(!made.asking)
            bluetooth.busy = ""
            bluetooth.see([connected(remote)])
            verify(made.asking)
            return made
        }
        function arrows(made) { for (const key of made.order.slice()) verify(made.press(key, false, false)) }
        function wrong(made) { return made.order[made.right] === Qt.Key_Left ? Qt.Key_Right : Qt.Key_Left }

        function test_itHelpsWhenNobodyPresses() {
            const made = begin()
            bluetooth.see([remote])
            compare(bluetooth.asked, [])
            tryVerify(() => made.helping)
            verify(bluetooth.on && bluetooth.looking)
            const turn = made.turn
            made.next.interval = 10
            tryVerify(() => made.turn > turn)
        }
        function test_onlyOnTheFirstPage() {
            const made = createTemporaryObject(first, top)
            made.wait.interval = 10
            wait(100)
            verify(!made.waited && !made.helping && !bluetooth.on)
        }
        function test_whoeverHasSomethingPluggedInGetsMoreTime() {
            const made = createTemporaryObject(first, top)
            const usual = made.wait.interval
            made.plugged = true
            verify(made.wait.interval > usual)
        }
        function test_itIsNotTrustedBeforeTheArrows() {
            const made = asking()
            compare(bluetooth.trusted, [])
            verify(!made.found)
            verify(made.order.length >= 5)
            // Nothing that it sends goes further.
            verify(made.press(Qt.Key_Return, false, false))
            verify(made.press(Qt.Key_HomePage, false, false))
            verify(!made.touched)
            arrows(made)
            compare(bluetooth.trusted, ["r"])
            compare(made.found, "A Remote")
            verify(!made.asking && !made.touched)
            // The last arrow, held on, and then the first press that counts.
            verify(made.press(Qt.Key_Left, false, true))
            verify(!made.press(Qt.Key_Return, false, false))
            verify(made.touched)
            compare(bluetooth.forgotten, [])
            verify(bluetooth.on)
        }
        function test_wrongArrowsAreForgotten() {
            const made = asking()
            const before = made.order
            made.press(before[0], false, false)
            made.press(wrong(made), false, false)
            verify(made.asking && made.right === 0)
            made.press(wrong(made), false, false)
            verify(!made.asking)
            compare(bluetooth.forgotten, ["r"])
            compare(bluetooth.trusted, [])
        }
        function test_whoGuessesGetsOnlySoMany() {
            const made = helping()
            for (let at = 0; at < 20; at++) {
                const one = Object.assign({}, remote, { id: "g" + at })
                bluetooth.see([one])
                bluetooth.busy = ""
                bluetooth.see([connected(one)])
                if (!made.asking) break
                made.press(wrong(made), false, false)
                made.press(wrong(made), false, false)
            }
            compare(bluetooth.asked.length, 5)
            verify(!made.helping)
        }
        function test_backAndSilenceForgetItToo() {
            let made = asking()
            made.press(Qt.Key_Escape, true, false)
            compare(bluetooth.forgotten, ["r"])
            made.on = false
            bluetooth.reset()
            made = asking()
            made.patience.interval = 10
            tryVerify(() => bluetooth.forgotten.length === 1)
            verify(!made.asking && made.helping)
        }
        function test_aNeighboursDoesNotKeepOthersOut() {
            const made = helping()
            bluetooth.see([other, remote])
            compare(bluetooth.asked, ["a"])
            bluetooth.busy = ""
            bluetooth.see([connected(other), remote])
            compare(bluetooth.asked, ["a"])
            made.patience.interval = 10
            tryCompare(bluetooth, "asked", ["a", "r"])
        }
        function test_aSlowOneDoesNotKeepOthersOut() {
            const made = helping()
            made.again.interval = 10
            bluetooth.see([other, remote])
            wait(100)
            compare(bluetooth.asked, ["a"])
            bluetooth.fail()
            compare(bluetooth.asked, ["a", "r"])
        }
        function test_oneThatRefusesIsAskedAgainLater() {
            const made = helping()
            bluetooth.see([remote])
            bluetooth.fail()
            bluetooth.see([remote])
            compare(bluetooth.asked, ["r"])
            verify(bluetooth.looking)
            made.again.interval = 10
            tryCompare(bluetooth, "asked", ["r", "r"])
        }
        function test_oneThatNeverShowsUpIsLeft() {
            const made = helping()
            bluetooth.see([remote])
            made.lost.interval = 10
            wait(100)
            compare(bluetooth.forgotten, [])
            bluetooth.busy = ""
            tryCompare(bluetooth, "forgotten", ["r"])
        }
        function test_leftUnconfirmedBeforeARestart() {
            const made = helping()
            bluetooth.see([connected(remote)])
            compare(bluetooth.forgotten, ["r"])
            verify(!made.found)
        }
        function test_confirmedBeforeARestart() {
            const made = helping()
            bluetooth.see([Object.assign(connected(remote), { trusted: true }), other])
            compare(made.found, "A Remote")
            compare(bluetooth.asked, [])
        }
        function test_itLeavesKeyboardsAlone() {
            helping()
            bluetooth.see([keyboard])
            compare(bluetooth.asked, [])
        }
        function test_aPressEndsIt() {
            const made = helping()
            verify(!made.press(Qt.Key_Down, false, false))
            verify(!made.helping && !bluetooth.looking)
            bluetooth.see([remote])
            compare(bluetooth.asked, [])
            // It had turned it on for nothing.
            verify(!bluetooth.on)
        }
        function test_aPressWhileItConnects() {
            const made = helping()
            made.early.interval = 100
            bluetooth.see([remote])
            // It may come from the remote itself, so it does nothing.
            verify(made.press(Qt.Key_Return, false, false))
            verify(!made.touched)
            // It did not: then whoever pressed goes on, and what was connecting does not.
            tryVerify(() => made.touched)
            compare(bluetooth.forgotten, ["r"])
            verify(!made.candidate)
        }
        function test_bluetoothThatWasOnStaysOn() {
            bluetooth.on = true
            const made = helping()
            made.touched = true
            verify(bluetooth.on)
        }
        function test_withoutBluetoothItSaysNothing() {
            bluetooth.able = false
            const made = begin()
            tryVerify(() => made.waited)
            verify(!made.helping && !bluetooth.on)
        }
    }
}
