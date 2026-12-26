// The page that listens: the microphone is on only while the page is there, and there is always a way on.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    property var did: []
    property var heard: null
    QtObject { id: place; property bool rightToLeft: false }
    QtObject { id: sound; function pauseAll() { top.did.push("pause") } }
    QtObject {
        id: listen
        property string does
        property double level: 0.5
        signal heard(string words)
        signal failed(string why)
        function begin(hint) { does = "hears"; top.did.push("begin " + hint) }
        function finish() { does = "thinks"; top.did.push("finish") }
        function cancel() { does = ""; top.did.push("cancel") }
    }
    Item { id: home; focus: true }
    ListenPage { id: page; from: home }

    TestCase {
        name: "Listen"
        when: windowShown
        function init() {
            did = []; heard = null
            page.ask({ about: "For example", hint: "jazz", done: words => top.heard = words, types: () => top.did.push("types") })
            compare(did, ["pause", "begin jazz"])
            did = []
        }
        function cleanup() { page.hide(); compare(listen.does, "") }
        function test_hears() {
            verify(page.spokenTitle[1].includes("listening"))
            keyClick(Qt.Key_Return)
            compare(did, ["finish"])
            verify(!page.spokenTitle[1].includes("listening"))
            listen.does = ""
            listen.heard("play jazz")
            compare(heard, "play jazz")
            compare(page.visible, false)
            verify(home.activeFocus)
        }
        function test_oneMoreTime() {
            listen.does = ""
            listen.heard("")
            compare(heard, null)
            compare(page.visible, true)
            verify(page.trouble)
            did = []
            keyClick(Qt.Key_Return)
            compare(did, ["pause", "begin jazz"])
            compare(page.trouble, "")
            listen.failed("deaf")
            verify(page.trouble.includes("microphone"))
            listen.failed("broken")
            verify(!page.trouble.includes("microphone"))
            compare(page.spokenTitle[1], page.trouble)
            // These are of the download, not of this page.
            page.again()
            listen.failed("lost")
            compare(page.trouble, "")
            listen.failed("deaf")
            keyClick(Qt.Key_Right)
            keyClick(Qt.Key_Return)
            compare(did[did.length - 1], "types")
        }
        function test_typing() {
            keyClick(Qt.Key_Right)
            keyClick(Qt.Key_Return)
            verify(did.includes("cancel"))
            compare(did[did.length - 1], "types")
            compare(page.visible, false)
        }
        function test_leaving_data() { return [{ tag: "Back", key: Qt.Key_Back }, { tag: "Escape", key: Qt.Key_Escape }] }
        function test_leaving(data) {
            keyClick(data.key)
            compare(page.visible, false)
            compare(listen.does, "")
            listen.heard("too late")
            compare(heard, null)
        }
        // The PIN page, a menu or an app: nobody would see that it listens.
        function test_covered() {
            page.covered = true
            compare(page.visible, false)
            compare(listen.does, "")
            page.ask({ hint: "jazz", done: words => top.heard = words, types: () => {} })
            compare(page.visible, false)
            compare(listen.does, "")
            page.covered = false
        }
        // However it goes away.
        function test_hidden() {
            page.visible = false
            compare(listen.does, "")
        }
    }
}
