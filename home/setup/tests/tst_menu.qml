// The quick menu over the home screen, while an app is starting under it.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    property var closed: []
    QtObject {
        id: windows
        property bool works: true
        property bool atHome: true
        property string front: ""
        property var open: []
        function windowOf(id) { return "" }
        function goHome() {}
        function closeApp(window) { top.closed = [...top.closed, window] }
    }
    QtObject { id: device; property real size: 1; property bool contrast: false; property bool calm: true; property string time: "7:10"; property string date }
    QtObject { id: place; property bool rightToLeft: false }
    QtObject { id: family; property string who: "grown"; property var child: null; property var children: [] }
    QtObject { id: keys; function take(who) {} }
    QtObject { id: playing; property var now: ({}); property var small: ({}) }
    QtObject { id: corner; property var atHome: Qt.rect(0, 0, 0, 0); property var now: ({}); property bool heard: false; property bool within: false; function may(window) { return false } }
    QtObject { id: sound; property bool works: true; property bool muted: false; property int volume: 40; property var outputs: []; function mute() {} function step(by) {} }
    QtObject { id: batteries; property var list: []; function look() {} }
    QtObject { id: bluetooth; property var devices: [] }
    QtObject { id: pointer; property bool able: true; function fits(id) { return false } function stopsUnderMenu(id) { return false } }
    QtObject { id: apps; property var home: []; property var others: []; property var allowed: [] }
    QuickMenu { id: menu; width: 1920; height: 1080 }

    TestCase {
        name: "Menu"
        when: windowShown
        function lines() { return findChild(menu.contentItem, "lines") }
        function labels() { return menu.list.map(line => line.label) }
        function begin() {
            top.closed = []
            windows.atHome = true; windows.front = ""; windows.open = [{ id: "org.example.Old", window: "old", name: "Old", app: "Old" }]
            menu.show()
            compare(labels()[0], "Volume")
        }
        // In front first, and in the list of what is open only then.
        function comes() { windows.front = "new"; windows.atHome = false; windows.open = [{ id: "org.example.New", window: "new", name: "New", app: "New" }, ...windows.open] }
        function cleanup() { menu.hide() }

        function test_anAppThatCameCanBeClosed() {
            begin()
            comes()
            tryVerify(() => labels().includes("Close New"))
            compare(labels().slice(0, 4), ["Home screen", "Close New", "Volume", "The arrows move a pointer"])
            verify(labels().includes("Old"))
            compare(lines().currentIndex, 0)
            menu.list[1].run()
            compare(top.closed, ["new"])
        }
        // Somebody counts their way down: the remote stays on its line.
        function test_theRemoteStaysWhereItWas() {
            begin()
            keyClick(Qt.Key_Down)
            compare(menu.list[lines().currentIndex].label, "Old")
            comes()
            tryVerify(() => labels().includes("Close New"))
            compare(menu.list[lines().currentIndex].label, "Old")
        }
        // The next press would leave the app that has just come.
        function test_whoIsAtTheVolumeStaysThere() {
            begin()
            keyClick(Qt.Key_Left)
            comes()
            tryVerify(() => labels().includes("Close New"))
            compare(menu.list[lines().currentIndex].label, "Volume")
        }
        // The line that turns the device off asks again, and the remote does not land on another one.
        function test_turningOffIsAskedAnew() {
            begin()
            lines().used = true
            lines().currentIndex = lines().stay = menu.list.findIndex(line => line.label === "Turn off")
            menu.list[lines().currentIndex].run()
            compare(menu.sure, "off")
            comes()
            tryVerify(() => labels().includes("Close New"))
            compare(menu.sure, "")
            compare(menu.list[lines().currentIndex].label, "Turn off")
        }
        // Some show a small window first, which cannot be closed any more once it is gone.
        function test_aFirstWindowThatGoes() {
            begin()
            comes()
            tryVerify(() => labels().includes("Close New"))
            windows.open = [{ id: "org.example.New", window: "main", name: "New", app: "New" }, ...windows.open.slice(1)]
            windows.front = "main"
            tryVerify(() => menu.front.window === "main")
            menu.list.find(line => line.label === "Close New").run()
            compare(top.closed, ["main"])
        }
        // The app ends by itself, and the one it was opened from is there again. The next press must not close that.
        function test_closeIsNotForAnotherApp() {
            begin()
            comes()
            tryVerify(() => labels().includes("Close New"))
            keyClick(Qt.Key_Down)
            compare(menu.list[lines().currentIndex].label, "Close New")
            windows.open = windows.open.slice(1)
            windows.front = "old"
            tryVerify(() => labels().includes("Close Old"))
            compare(menu.list[lines().currentIndex].label, "Home screen")
        }
        // Another app that opens while one was there before adds nothing under somebody's thumb.
        function test_overAnAppNothingChanges() {
            begin()
            menu.hide()
            comes()
            menu.show()
            const before = labels()
            windows.open = [{ id: "org.example.Third", window: "third", name: "Third", app: "Third" }, ...windows.open]
            windows.front = "third"
            wait(20)
            compare(labels(), before)
        }
    }
}
