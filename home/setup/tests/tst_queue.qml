// What is said over everything, one after the other.
import QtQuick
import QtTest
import "../../ui/queue.mjs" as Queue

TestCase {
    name: "Queue"
    readonly property var way: ({ topic: "way", title: "Way", text: "x", waits: true })
    function titles(state) { return [state.note, ...state.waiting].map(one => one ? one.title : "") }
    function said(...all) { return all.reduce((state, what) => Queue.say(state, what, 0), Queue.none) }

    function test_oneAfterTheOther() {
        let state = said({ title: "a" }, { title: "b" }, { title: "c" })
        compare(titles(state), ["a", "b", "c"])
        state = Queue.next(Queue.next(state, 0), 0)
        compare(titles(state), ["c"])
        compare(Queue.next(state, 0).note, null)
    }
    function test_aTopicIsSaidOnce() {
        compare(titles(said({ title: "a", topic: "t" }, { title: "b", topic: "t" })), ["b"])
        compare(titles(said({ title: "a" }, { title: "b", topic: "t" }, { title: "c", topic: "t" })), ["a", "c"])
    }
    function test_whatStaysMakesRoom() {
        const state = said({ title: "s", stays: true }, { title: "a" }, { title: "b" })
        compare(titles(state), ["a", "b", "s"])
        compare(titles(Queue.next(Queue.next(state, 0), 0)), ["s"])
    }
    function test_theWayComesBackForTheRest() {
        let state = Queue.say(Queue.none, way, 1000)
        compare(Queue.time(state.note), 25000)
        verify(!state.note.again)
        state = Queue.next(Queue.say(state, { title: "a" }, 11000), 17000)
        compare(state.note.title, "Way")
        verify(state.note.again)
        compare(Queue.time(state.note), 15000)
        // Again, and near its end: long enough to be read.
        state = Queue.next(Queue.say(state, { title: "b" }, 31000), 40000)
        compare(Queue.time(state.note), 5000)
    }
    function test_theClockIsSetBack() {
        const state = Queue.next(Queue.say(Queue.say(Queue.none, way, 3600000), { title: "a" }, 0), 0)
        compare(Queue.time(state.note), 25000)
    }
    function test_whatHasTimeWaitsForAQuestion() {
        const came = { topic: "maze", title: "Maze is here", calm: true }
        let state = Queue.say(said({ title: "a" }), came, 0, false)
        compare(titles(state), ["a"])
        compare(state.kept.length, 1)
        // What else is said does not wait, and nothing forgets the one that is kept.
        state = Queue.next(Queue.say(state, { title: "b" }, 0, false), 0)
        state = Queue.next(state, 0)
        compare(state.note, null)
        state = Queue.say(state, { topic: "duck", title: "Duck is here", calm: true }, 0, false)
        compare(titles(Queue.calm(state, 0)), ["Maze is here", "Duck is here"])
        compare(Queue.calm(state, 0).kept, [])
        compare(titles(Queue.say(Queue.none, came, 0, true)), ["Maze is here"])
        // The newer one about it counts, and one that is removed again is not said.
        const gone = Queue.say(state, { topic: "maze", title: "Maze was removed" }, 0, false)
        compare(titles(gone), ["Maze was removed"])
        compare(gone.kept.map(one => one.title), ["Duck is here"])
        compare(Queue.drop(state, one => one.topic === "maze", 0).kept.length, 1)
        // Only the latest of many.
        for (let at = 0; at < 9; at++) state = Queue.say(state, { title: "n" + at, calm: true }, 0, false)
        compare(state.kept.map(one => one.title), ["n4", "n5", "n6", "n7", "n8"])
        compare(Queue.calm(state, 0).kept, [])
    }
    function test_dropped() {
        const is = one => one.topic === "way"
        compare(titles(Queue.drop(said(way, { title: "a" }), is, 0)), ["a"])
        compare(titles(Queue.drop(said({ title: "a" }, { title: "b" }), is, 0)), ["a", "b"])
        compare(Queue.drop(said(way), is, 0).note, null)
    }
}
