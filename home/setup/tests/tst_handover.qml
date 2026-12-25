// Giving the remote away, with a service that is slow, silent or refuses.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    property bool asking: false
    property int choosing: 0
    property var said: []
    property var stages: []
    readonly property string stage: over.waits ? "who" : family.who === "grown" ? "grown" : family.who ? "child" : "who"
    onStageChanged: stages = [...stages, stage]
    // Answers in the order in which it was asked. What it says is known before who asked hears of it.
    QtObject {
        id: family
        property string who
        property var queue: []
        property bool auto: false
        function ask(what, then) { queue = [...queue, [what, then]]; if (auto) answer("") }
        function next() { const first = queue[0]; queue = queue.slice(1); return first }
        function answer(refusal) {
            const [what, then] = next()
            if (!refusal) who = what.who || ""
            then(refusal, { who: who || null, error: refusal })
        }
        function late() { next()[1]("no answer", {}) }
    }
    function choose(who) { choosing++; family.ask({ do: "be", who: who }, why => { choosing--; if (!why) over.end() }) }
    HandOver { id: over; busy: top.asking || top.choosing; onTrouble: why => top.said = [...top.said, why] }

    TestCase {
        name: "HandOver"
        when: windowShown
        function init() {
            over.end()
            over.again.stop()
            over.again.interval = 20
            top.asking = false; top.choosing = 0
            family.auto = false; family.queue = []; family.who = "grown"
            top.said = []; top.stages = []
        }
        // It did not ask again, although it had the time for it.
        function isStill() { wait(100); compare(family.queue.length, 0) }
        function test_theQuestionIsThereAtOnce() {
            over.begin()
            compare(top.stage, "who")
            family.answer("")
            verify(!over.waits)
            compare(top.stages, ["who"])
            top.choose("a"); family.answer("")
            compare(top.stage, "child")
            compare(top.said, [])
        }
        function test_withoutAnAnswerItStaysAndAsksAgain() {
            over.begin()
            for (let i = 0; i < 2; i++) {
                family.late()
                compare(top.stage, "who")
                tryVerify(() => family.queue.length === 1)
            }
            compare(top.said, ["no answer"])
            family.answer("")
            verify(!over.waits)
            compare(top.stages, ["who"])
        }
        function test_aRefusalIsNoEnd() {
            over.begin()
            family.answer("Not now")
            compare(top.stage, "who")
            compare(top.said, ["Not now"])
            tryVerify(() => family.queue.length === 1)
        }
        function test_theLastChildWasJustRemoved() {
            over.begin()
            family.next()[1]("", { who: "grown", children: [] })
            compare(top.stage, "grown")
            isStill()
        }
        function test_whoWasQuickerThanTheAnswer() {
            over.begin()
            top.choose("a")
            family.answer("")
            compare(top.stage, "who")
            family.answer("")
            compare(top.stages, ["who", "child"])
        }
        function test_whatWasChosenIsNotTakenBack() {
            over.begin()
            family.late()
            top.choose("a"); top.choose("b")
            family.late()
            wait(100)
            compare(family.queue.length, 1)
            family.answer("")
            compare(family.who, "b")
            compare(top.stage, "child")
            isStill()
        }
        function test_notWhileThePinIsAsked() {
            over.begin()
            family.late()
            top.asking = true
            isStill()
            top.asking = false
            top.choose("grown"); family.answer("")
            compare(top.stage, "grown")
            isStill()
        }
    }
}
