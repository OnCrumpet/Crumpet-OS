// OK pressed and held, also while the device is too busy to notice in time.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    property int taps: 0
    property int holds: 0
    Press { id: press; holds: true; onPressed: top.taps++; onHeld: top.holds++ }

    TestCase {
        name: "Press"
        function key(more) { return Object.assign({ key: Qt.Key_Return, isAutoRepeat: false }, more) }
        Timer { id: finger; interval: 600; onTriggered: press.keyUp({ key: Qt.Key_Return, isAutoRepeat: false }) }
        function init() { press.letGo(); press.wasDownFor = () => -1; top.taps = top.holds = 0 }
        function test_short() {
            press.keyDown(key()); press.keyUp(key())
            compare(top.taps, 1)
            wait(700) // Nothing may come of it later.
            compare(top.holds, 0)
        }
        function test_held() {
            press.keyDown(key())
            tryCompare(top, "holds", 1)
            press.keyUp(key())
            compare(top.taps, 0)
        }
        // The press itself was read late, and the release right after it.
        function test_heldWhileBusy() {
            press.wasDownFor = key => key === Qt.Key_Return ? 1500 : -1
            press.keyDown(key()); press.keyUp(key())
            compare(top.holds, 1)
            compare(top.taps, 0)
        }
        function test_shortByItsOwnClock() {
            press.wasDownFor = () => 80
            press.keyDown(key()); press.keyUp(key())
            compare(top.taps, 1)
            compare(top.holds, 0)
        }
        // The release is there when the program gets to it, only it is read after the timer that ran out before it.
        function test_shortWhileBusy() {
            press.keyDown(key())
            finger.start()
            wait(60) // Timers in QML start to run with the next turn.
            const until = Date.now() + 900
            while (Date.now() < until) {}
            tryCompare(top, "taps", 1)
            compare(top.holds, 0)
        }
    }
}
