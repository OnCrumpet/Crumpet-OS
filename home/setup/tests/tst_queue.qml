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
    function test_dropped() {
        const is = one => one.topic === "way"
        compare(titles(Queue.drop(said(way, { title: "a" }), is, 0)), ["a"])
        compare(titles(Queue.drop(said({ title: "a" }, { title: "b" }), is, 0)), ["a", "b"])
        compare(Queue.drop(said(way), is, 0).note, null)
    }
}
