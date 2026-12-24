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
            made.wait.interval = made.slip.interval = 10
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
        function test_notWhileSomethingIsPluggedIn() {
            const made = helping()
            bluetooth.see([remote])
            compare(bluetooth.asked, ["r"])
            made.plugged = true
            verify(!made.helping && !made.candidate)
            compare(bluetooth.forgotten, ["r"])
        }
        function test_itIsNotTrustedBeforeTheArrows() {
            const made = asking()
            compare(bluetooth.trusted, [])
            verify(!made.found)
            verify(made.order.length >= 6)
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
        function test_afterTheRightOneNobodyElse() {
            const made = asking()
            arrows(made)
            // The list can be late with saying that it is trusted.
            bluetooth.see([connected(remote), other])
            compare(bluetooth.forgotten, [])
            compare(bluetooth.asked, ["r"])
            verify(!bluetooth.looking && made.helping)
        }
        function test_itAsksOnlyWhenPairedAndConnected() {
            for (const order of [["paired", "connected"], ["connected", "paired"]]) {
                const made = helping()
                bluetooth.see([remote])
                const one = Object.assign({}, remote, { [order[0]]: true })
                bluetooth.see([one])
                verify(!made.asking)
                bluetooth.see([Object.assign({}, one, { [order[1]]: true })])
                verify(made.asking)
                made.on = false
                bluetooth.reset()
            }
        }
        function test_nothingDisturbsWhoIsPressing() {
            const made = helping()
            made.early.interval = made.lost.interval = 50
            bluetooth.see([remote])
            // Just before it counts as connected.
            verify(made.press(Qt.Key_Return, false, false))
            bluetooth.busy = ""
            bluetooth.see([connected(remote)])
            const order = made.order
            made.press(order[0], false, false)
            bluetooth.see([connected(remote), other])
            wait(200)
            compare(made.order, order)
            compare(made.right, 1)
            verify(!made.touched)
            // It falls asleep and comes back.
            bluetooth.see([Object.assign({}, remote, { paired: true }), other])
            bluetooth.see([connected(remote), other])
            compare(made.right, 1)
        }
        function test_thereIsTimeToReadInEveryLanguage() {
            const made = createTemporaryObject(first, top)
            verify(made.patience.interval > made.next.interval * 12)
        }
        function test_wrongArrowsAreForgotten() {
            const made = asking()
            made.press(made.order[0], false, false)
            made.press(wrong(made), false, false)
            verify(made.asking && made.right === 0)
            // Whoever is still at the old ones loses nothing.
            made.press(wrong(made), false, false)
            compare(made.wrong, 1)
            tryVerify(() => !made.slip.running)
            made.press(wrong(made), false, false)
            tryVerify(() => !made.slip.running)
            made.press(wrong(made), false, false)
            verify(!made.asking)
            compare(bluetooth.forgotten, ["r"])
            compare(bluetooth.trusted, [])
        }
        function test_aRefusedOneDoesNothingUntilItIsGone() {
            const made = asking()
            made.grace.interval = 50
            made.press(Qt.Key_Escape, true, false)
            wait(200)
            // Bluetooth has not said yet that it is gone.
            verify(made.locked)
            verify(made.press(Qt.Key_Return, false, false))
            verify(!made.touched)
            bluetooth.gone()
            // What it sent last may still be on its way.
            verify(made.press(Qt.Key_Return, false, false))
            tryVerify(() => !made.locked)
            verify(!made.press(Qt.Key_Return, false, false))
        }
        function test_whoGuessesGetsOnlySoMany() {
            const made = helping()
            made.grace.interval = 1
            made.rest.interval = 300
            for (let at = 0; at < 5; at++) {
                const one = Object.assign({}, remote, { id: "g" + at })
                tryVerify(() => !made.locked)
                bluetooth.see([one])
                compare(bluetooth.asked.length, at + 1)
                bluetooth.busy = ""
                bluetooth.see([connected(one)])
                made.press(Qt.Key_Escape, true, false)
                bluetooth.gone()
            }
            tryVerify(() => !made.locked)
            bluetooth.see([remote])
            compare(bluetooth.asked.length, 5)
            // The words stay, and after a pause it goes on.
            verify(made.helping && !bluetooth.looking)
            tryCompare(bluetooth, "asked", ["g0", "g1", "g2", "g3", "g4", "r"])
        }
        function test_whoCameFirstHasItsTurnFirst() {
            const made = helping()
            made.grace.interval = 1
            bluetooth.see([other])
            bluetooth.see([Object.assign({}, other, { id: "b" }), other, remote])
            bluetooth.fail()
            bluetooth.gone()
            // New ones that push in by their name.
            bluetooth.see([Object.assign({}, other, { id: "c" }), remote])
            tryVerify(() => bluetooth.asked.length === 2)
            verify(bluetooth.asked[1] !== "c")
        }
        function test_backAndSilenceForgetItToo() {
            let made = asking()
            made.press(Qt.Key_Escape, true, false)
            compare(bluetooth.forgotten, ["r"])
            made.on = false
            bluetooth.reset()
            made = asking()
            made.patience.interval = 10
            tryCompare(bluetooth, "forgotten", ["r"])
            verify(!made.asking && made.helping)
        }
        function test_aNeighboursDoesNotKeepOthersOut() {
            const made = helping()
            bluetooth.see([other, remote])
            compare(bluetooth.asked, ["a"])
            bluetooth.busy = ""
            bluetooth.see([connected(other), remote])
            compare(bluetooth.asked, ["a"])
            made.grace.interval = 1
            made.patience.interval = 10
            tryVerify(() => !made.asking)
            bluetooth.gone()
            tryCompare(bluetooth, "asked", ["a", "r"])
        }
        function test_aSlowOneDoesNotKeepOthersOut() {
            const made = helping()
            made.again.interval = 10
            bluetooth.see([other, remote])
            wait(100)
            compare(bluetooth.asked, ["a"])
            made.grace.interval = 1
            bluetooth.fail()
            tryCompare(bluetooth, "asked", ["a", "r"])
        }
        function test_oneThatRefusesIsAskedAgainLater() {
            const made = helping()
            bluetooth.see([remote])
            bluetooth.fail()
            bluetooth.see([remote])
            compare(bluetooth.asked, ["r"])
            made.grace.interval = 1
            tryVerify(() => bluetooth.looking)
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
            // It may call itself something else by now, and need not wait until the help starts.
            const made = createTemporaryObject(first, top, { on: true })
            made.grace.interval = 10
            bluetooth.see([connected(keyboard)])
            compare(bluetooth.forgotten, ["k"])
            verify(made.press(Qt.Key_Return, false, false))
            verify(!made.touched)
            bluetooth.gone()
            tryVerify(() => !made.locked)
            verify(!made.press(Qt.Key_Return, false, false))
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
            // Turned off now, it would keep the one that has to go.
            verify(bluetooth.on)
            made.grace.interval = 1
            bluetooth.gone()
            tryVerify(() => !bluetooth.on)
        }
        function test_aFingerNeedNotWait() {
            const made = asking()
            made.point()
            verify(!made.asking && !made.touched)
            made.grace.interval = 1
            bluetooth.gone()
            tryVerify(() => !made.locked)
            made.point()
            verify(made.touched)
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
