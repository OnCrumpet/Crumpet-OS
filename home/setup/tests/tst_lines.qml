// The list one goes through with a remote.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 400; height: 400
    property int ran: 0
    readonly property var many: Array.from({ length: 12 }, (_, i) => ({ label: "Line " + i, run: () => ran++ }))
    Lines { id: lines; width: 300; height: 300; focus: true }

    TestCase {
        name: "Lines"
        when: windowShown
        function init() { lines.list = []; top.ran = 0 }
        function arrow() { return Array.from(top.children).find(c => c.name === "down") }
        function test_anArrowShowsThatThereIsMore() {
            lines.list = top.many; lines.toFirst()
            tryVerify(() => arrow().visible)
            verify(arrow().y >= lines.y + lines.height)
            for (let i = 0; i < 20; i++) lines.step(1)
            tryVerify(() => !arrow().visible)
            lines.list = top.many.slice(0, 2)
            tryVerify(() => !arrow().visible)
        }
        function test_whatTakesAWhileKeepsThePlace() {
            const other = { label: "Automatic", run: () => top.ran += 100 }
            lines.list = [{ kind: "says", label: "Version" }, { label: "Look", run: () => top.ran++ }, other]
            lines.toFirst(); lines.forceActiveFocus()
            compare(lines.currentIndex, 1)
            lines.list = [{ kind: "says", label: "Version" }, { label: "Looking" }, other]
            compare(lines.currentIndex, 1)
            keyClick(Qt.Key_Return)
            compare(top.ran, 0)
            lines.list = [{ kind: "says", label: "Version" }, { label: "Try again", run: () => top.ran++ }, other]
            keyClick(Qt.Key_Return)
            compare(top.ran, 1)
        }
        function test_upLeadsRoundButNotToALineInRed() {
            const three = ["Rename", "Move", "Take it away"].map(label => ({ label: label, run: () => top.ran++ }))
            lines.round = true
            lines.list = three
            lines.toFirst(); lines.forceActiveFocus()
            keyClick(Qt.Key_Up)
            compare(lines.currentIndex, 2)
            keyClick(Qt.Key_Down)
            compare(lines.currentIndex, 0)
            lines.list = [three[0], three[1], Object.assign({ danger: true }, three[2])]
            lines.toFirst()
            // To the one before it, as somebody who saw nothing move pressed OK at the top.
            keyClick(Qt.Key_Up)
            compare(lines.currentIndex, 1)
            keyClick(Qt.Key_Down)
            compare(lines.currentIndex, 2)
            lines.round = false
        }
        function test_leftAndRightGoFromLetterToLetter() {
            const names = ["Albania", "Austria", "Belgium", "Canada", "Chile", "Cuba"]
            lines.list = lines.lettered(names.map(name => ({ label: name, letter: name[0], run: () => top.ran++ })))
            compare(lines.list.filter(line => line.kind === "head").map(line => line.label), ["A", "B", "C"])
            lines.toFirst(); lines.forceActiveFocus()
            const at = () => lines.list[lines.currentIndex].label
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Right)
            compare(at(), "Belgium")
            keyClick(Qt.Key_Right)
            compare(at(), "Canada")
            keyClick(Qt.Key_Right)
            compare(at(), "Canada")
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Left)
            compare(at(), "Canada")
            keyClick(Qt.Key_Left)
            compare(at(), "Belgium")
            verify(lines.leapToLetter("a"))
            compare(at(), "Albania")
            verify(!lines.leapToLetter("x"))
            // The same line when the list is made anew.
            lines.leapToLetter("c")
            lines.list = lines.list.slice()
            compare(at(), "Canada")
            compare(top.ran, 0)
        }
        // A new line lights up slowly, so with a new one for each press its words are dark on dark.
        function test_aLineThatSaysAnotherValueStaysTheSame() {
            const at = value => [{ label: "Home" }, { kind: "slider", label: "Volume", value: value, change: () => {} }]
            lines.list = at(40)
            lines.toFirst(); lines.step(1); lines.forceActiveFocus()
            const before = lines.currentItem
            lines.list = at(35)
            verify(lines.currentItem === before)
            compare(lines.currentItem.modelData.value, 35)
            lines.list = [...at(30), { label: "Settings" }]
            compare(lines.count, 3)
            compare(lines.currentIndex, 1)
            compare(lines.currentItem.modelData.value, 30)
        }
        // The time each day is there for school days and for days off.
        function test_ofTwoWithTheSameWordsItStaysOnTheSecond() {
            const day = [{ label: "Time" }, { label: "Not before" }], web = [{ label: "Every website" }]
            for (const [before, after] of [[web, []], [[], web]]) {
                lines.list = [...before, ...day, { label: "Weekend" }, ...day]
                lines.toFirst(); lines.step(before.length + 3)
                compare(lines.currentItem.modelData.label, "Time")
                lines.list = [...after, ...day, { label: "Weekend" }, ...day]
                compare(lines.currentIndex, after.length + 3)
                // And on the first of them.
                lines.list = [...before, ...day, { label: "Weekend" }, ...day]
                lines.toFirst(); lines.step(before.length)
                lines.list = [...after, ...day, { label: "Weekend" }, ...day]
                compare(lines.currentIndex, after.length)
                // One of them goes.
                lines.list = [...day, { label: "Weekend" }, ...day]
                lines.toFirst(); lines.step(3)
                lines.list = [...web, ...day]
                compare(lines.currentIndex, 1)
            }
        }
        SignalSpy { id: moves; target: lines; signalName: "currentIndexChanged" }
        // "Turn off" becomes "Press again: Turn off", which is forgotten when the remote leaves the line.
        function test_newWordsDoNotMoveTheRemote() {
            lines.list = [{ label: "Restart" }, { label: "Turn off" }]
            lines.toFirst(); lines.step(1)
            moves.clear()
            lines.list = [{ label: "Restart" }, { label: "Press again: Turn off" }]
            compare(moves.count, 0)
            compare(lines.currentIndex, 1)
            compare(lines.currentItem.modelData.label, "Press again: Turn off")
        }
        function test_aLineWithNewWordsKeepsThePlaceToo() {
            const last = { label: "Off" }
            lines.list = [{ label: "Sleep" }, { label: "Restart" }, last]
            lines.toFirst(); lines.step(1)
            lines.list = [{ label: "Sleep" }, { label: "Press again: Restart" }, last]
            lines.list = [{ label: "A film" }, { label: "Sleep" }, { label: "Press again: Restart" }, last]
            compare(lines.currentIndex, 2)
        }
    }
}
