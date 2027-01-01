// The page in System Settings, with a stand-in for what keeps the password.
import QtQuick
import QtTest
import "../ui"

Item {
    id: top
    width: 800; height: 700
    QtObject {
        id: kcm
        property QtObject lock: QtObject {
            property bool can: true
            property bool on: false
            property var asked: []
            signal chosen(string trouble, bool wrong)
            function look() {}
            function choose(password, old) { asked = [...asked, password + "/" + old] }
        }
    }
    Component { id: made; LockPassword { anchors.fill: parent } }

    TestCase {
        name: "LockPassword"
        when: windowShown
        property var page
        function init() {
            kcm.lock.on = false
            kcm.lock.asked = []
            page = createTemporaryObject(made, top)
            verify(page)
        }
        function field(name) { const found = findChild(page, name); verify(found, name); return found }
        function type(text) { for (const letter of text) keyClick(letter); keyClick(Qt.Key_Return) }

        function test_aFirstOne() {
            verify(!field("old").visible && !field("no").visible)
            field("fresh").forceActiveFocus()
            type("abcd")
            type("abce")
            compare(kcm.lock.asked, [])
            field("again").clear()
            type("abcd")
            compare(kcm.lock.asked, ["abcd/"])
            kcm.lock.on = true
            kcm.lock.chosen("", false)
            verify(field("answer").visible && field("answer").text)
            compare(field("fresh").text + field("again").text, "")
        }
        function test_tooShort() {
            field("fresh").forceActiveFocus()
            type("abc")
            type("abc")
            compare(kcm.lock.asked, [])
        }
        function test_aLongOneIsNotCut() {
            // Or the page would say that it is kept, and it would not open the lock.
            const long = "x".repeat(65)
            field("fresh").forceActiveFocus()
            type(long)
            type(long)
            compare(kcm.lock.asked, [long + "/"])
        }
        function test_changingNeedsTheOldOne() {
            kcm.lock.on = true
            field("fresh").text = field("again").text = "efgh"
            verify(!field("no").enabled)
            field("old").forceActiveFocus()
            type("nope")
            compare(kcm.lock.asked, ["efgh/nope"])
            kcm.lock.chosen("That is not the password.", true)
            compare(field("answer").text, "That is not the password.")
            // What was typed for the new one is still there, so Enter is enough.
            verify(field("old").activeFocus)
            type("abcd")
            compare(kcm.lock.asked, ["efgh/nope", "efgh/abcd"])
        }
        function test_switchingItOff() {
            kcm.lock.on = true
            field("old").text = "abcd"
            field("no").clicked()
            compare(kcm.lock.asked, ["/abcd"])
        }
    }
}
