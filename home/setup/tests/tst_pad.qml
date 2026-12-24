// Typing a PIN on the number pad, with arrows and with the number keys of a remote.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1280; height: 720
    property string typed
    Keyboard { id: board }

    TestCase {
        name: "Pad"
        when: windowShown
        function init() {
            top.typed = ""
            board.ask({ title: "PIN", secret: true, pad: true, least: 4, done: pin => top.typed = pin })
        }
        function test_numberKeysThenOk() {
            for (const key of [Qt.Key_1, Qt.Key_2]) keyClick(key)
            // Too early: nothing is typed, and nothing is lost.
            keyClick(Qt.Key_Return)
            compare(board.text, "12")
            verify(board.visible)
            for (const key of [Qt.Key_3, Qt.Key_4]) keyClick(key)
            keyClick(Qt.Key_Return)
            compare(top.typed, "1234")
            verify(!board.visible)
        }
        function test_arrows() {
            keyClick(Qt.Key_Return)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Return)
            compare(board.text, "50")
            keyClick(Qt.Key_Left)
            keyClick(Qt.Key_Return)
            compare(board.text, "5")
        }
        function test_onlyDigits() {
            keyClick(Qt.Key_A)
            compare(board.text, "")
        }
    }
}
