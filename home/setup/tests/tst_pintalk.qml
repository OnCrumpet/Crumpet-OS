// Choosing, changing and taking away a PIN, with stand-ins for the system and the page of digits.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    QtObject {
        id: one
        property var given: []
        signal chosen(string trouble, bool wrong)
        function choose(pin, old) { given.push([pin, old]) }
    }
    QtObject {
        id: paper
        property var asks: null
        property int cancelled: 0
        function ask(what) { asks = what }
        function done() { leave() } // As if its going counted as leaving.
        function leave() { const then = asks ? asks.leaves : null; asks = null; if (then) then() }
        function type(pin) { asks.does(pin) }
    }
    PinTalk { id: talk; pin: one; page: paper; choose: "new"; now: "now"; off: "off" }
    SignalSpy { id: kept; target: talk; signalName: "kept" }
    SignalSpy { id: left; target: talk; signalName: "left" }
    SignalSpy { id: failed; target: talk; signalName: "failed" }

    TestCase {
        name: "PinTalk"
        function init() { paper.leave(); talk.waiting = false; one.given = []; paper.cancelled = 0; kept.clear(); failed.clear(); left.clear() }
        function given() { return JSON.stringify(one.given) }
        function test_theFirstIsTypedTwice() {
            talk.set()
            compare(paper.asks.title, "new")
            paper.type("2580")
            compare(given(), "[]")
            paper.type("2581")
            compare(given(), "[]")
            compare(paper.asks.title, "new")
            verify(paper.asks.trouble)
            paper.type("2580"); paper.type("2580")
            compare(given(), '[["2580",""]]')
            verify(talk.busy)
            one.chosen("", false)
            verify(!paper.asks && !talk.busy)
            compare(kept.count, 1)
            compare(left.count, 0)
        }
        function test_anotherNeedsTheOldOne() {
            talk.change()
            compare(paper.asks.title, "now")
            paper.type("1111"); paper.type("2580"); paper.type("2580")
            compare(given(), '[["2580","1111"]]')
            one.chosen("Wrong.", true)
            compare(paper.asks.title, "now")
            compare(paper.asks.trouble, "Wrong.")
            compare(kept.count + failed.count, 0)
        }
        function test_twoPinsForTheFirst() {
            talk.also = "also"
            talk.change()
            compare(paper.asks.title, "now")
            paper.type("1111")
            compare(paper.asks.title, "also")
            paper.type("2222"); paper.type("2580"); paper.type("2580")
            compare(one.given, [["2580", "1111\n2222"]])
            one.chosen("Wrong.", true)
            compare(paper.asks.title, "now")
            talk.also = ""
        }
        function test_takingItAway() {
            talk.takeAway()
            compare(paper.asks.title, "off")
            paper.type("1111")
            compare(given(), '[["","1111"]]')
            one.chosen("Wrong.", true)
            compare(paper.asks.title, "off")
            paper.type("2222")
            // Typing it again would not help here.
            one.chosen("Still needed.", false)
            verify(!paper.asks && !talk.busy)
            compare(failed.count, 1)
            compare(failed.signalArguments[0][0], "Still needed.")
        }
        function test_leavingInTheMiddle() {
            talk.takeAway()
            paper.type("1111")
            paper.leave()
            verify(!talk.busy)
            // Its answer would be taken for the one to this.
            talk.set()
            verify(!talk.busy && !paper.asks)
            // The answer comes when somebody else may have the page.
            paper.ask({ title: "other", leaves: () => paper.cancelled++ })
            one.chosen("Wrong.", true)
            compare(paper.asks.title, "other")
            one.chosen("", false)
            compare(paper.asks.title, "other")
            compare(kept.count, 1)
            compare(paper.cancelled, 0)
        }
        function test_whatAskedBeforeIsCancelledOnce() {
            paper.ask({ title: "other", leaves: () => paper.cancelled++ })
            talk.set()
            compare(paper.cancelled, 1)
            paper.type("2580"); paper.type("2580")
            compare(paper.cancelled, 1)
        }
    }
}
