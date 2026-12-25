// The PIN of the system from the TV's settings, with the real page of digits and a stand-in for the system.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    property var given: []
    property int read: 0
    property int named: 0
    // Found by their names, as the real ones are.
    QtObject {
        id: systemPin
        property bool can: true
        property bool on: false
        signal chosen(string trouble, bool wrong)
        function choose(pin, old) { top.given.push([pin, old]) }
        function look() {}
    }
    QtObject { id: device; property real size: 1; property bool contrast: false; property bool calm: true; function readSystem() { top.read++ } }
    QtObject { id: family; property bool works: true; property var children: []; property var asked: null; property int looked: 0; function look() { looked++ } function ask(what, then) { asked = what.do; then("") } }
    QtObject { id: windows; property bool works: false; property bool atHome: true }
    QtObject { id: keys; function take(page, all) {} }
    QtObject { id: place; property bool rightToLeft: false }
    PinPage { id: page }
    SystemPin { id: talk; page: page }
    SignalSpy { id: failed; target: talk; signalName: "failed" }

    TestCase {
        name: "SystemPin"
        when: windowShown
        function init() { page.leave(); top.given = []; top.read = top.named = 0; family.children = []; failed.clear() }
        function type(pin) { for (const digit of pin) page.type(digit); page.submit() }
        function test_theFirstChildIsNamedAfterThePin() {
            talk.first(() => top.named++)
            verify(page.open)
            const said = page.text
            type("2580"); type("2580")
            compare(JSON.stringify(top.given), '[["2580",""]]')
            compare(top.named, 0)
            systemPin.chosen("", false)
            verify(!page.open)
            compare(top.named, 1)
            compare(top.read, 1)
            // Without a child nothing is said about children, and nothing comes after it.
            talk.first()
            verify(page.text !== said)
            type("2580"); type("2580")
            systemPin.chosen("", false)
            compare(top.named, 1)
        }
        function test_whoLeavesIsNotAskedForAName() {
            talk.first(() => top.named++)
            type("2580")
            page.leave()
            verify(!talk.busy)
            talk.change()
            type("1111"); type("2580"); type("2580")
            compare(JSON.stringify(top.given), '[["2580","1111"]]')
            systemPin.chosen("", false)
            compare(top.named, 0)
        }
        function test_aWrongOldOne() {
            talk.takeAway()
            const what = page.heading
            type("1111")
            systemPin.chosen("Wrong.", true)
            verify(page.open)
            compare(page.heading, what)
            compare(page.trouble, "Wrong.")
            type("2222")
            systemPin.chosen("Still needed.", false)
            verify(!page.open)
            compare(failed.count, 1)
        }
        function test_afterAFaultNothingIsLeftOver() {
            const looked = family.looked
            talk.first(() => top.named++)
            type("2580"); type("2580")
            systemPin.chosen("Full.", false)
            compare(family.looked, looked + 1)
            // The next time it is not about a child.
            talk.change()
            type("1111"); type("2580"); type("2580")
            systemPin.chosen("", false)
            compare(top.named, 0)
        }
    }
}
