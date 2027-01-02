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
    QtObject { id: device; property real size: 1; property bool contrast: false; property bool calm: true; property string time: "7:10"; property string date
        property var others: []; property var into: []; property int looks: 0
        function lookForOthers() { device.looks = device.looks + 1 } function restartInto(id) { into = [...into, id] } }
    QtObject { id: place; property bool rightToLeft: false }
    QtObject { id: family; property string who: "grown"; property var child: null; property var children: [] }
    QtObject { id: keys; function take(who) {} }
    QtObject { id: playing; property var now: ({}); property var small: ({}) }
    QtObject { id: corner; property var atHome: Qt.rect(0, 0, 0, 0); property var now: ({}); property bool heard: false; property bool within: false; function may(window) { return false } }
    QtObject { id: sound; property bool works: true; property bool muted: false; property int volume: 40; property var outputs: []; function mute() {} function step(by) {} }
    QtObject { id: batteries; property var list: []; function look() {} }
    QtObject { id: bluetooth; property var devices: [] }
    QtObject { id: night; property bool able: false; property bool on: false }
    QtObject { id: magnifier; property bool offered: false; property int level: 0; property int most: 4; property real zoom: Math.pow(2, level / 2); function look() {} }
    QtObject { id: bedtime; property int chosen: 0; property int left: 0; function set(minutes) { chosen = left = minutes } }
    QtObject { id: bells; property var alarms: [] }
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
        function cleanup() { menu.hide(); device.others = []; device.into = []; family.who = "grown" }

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
        // The sleep timer has a list of its own, and Back leads from it to its line.
        function test_sleepTimer() {
            begin()
            const at = labels().indexOf("Sleep timer")
            verify(at > 0 && labels()[at + 1] === "Sleep")
            menu.list[at].run()
            compare(labels().slice(0, 3), ["Turn the TV off in", "15 minutes", "30 minutes"])
            verify(!labels().includes("Leave it on"))
            keyClick(Qt.Key_Escape)
            compare(menu.list[lines().currentIndex].label, "Sleep timer")
            verify(menu.open)
            menu.list[at].run()
            ended.clear()
            menu.list[2].run()
            compare(bedtime.chosen, 30)
            verify(!menu.open)
            compare(ended.signalArguments[0][0], 30)
            // Once more: the remote is on what was chosen, and there is a way to end it.
            menu.showBedtime()
            compare(menu.list[lines().currentIndex].label, "30 minutes")
            menu.list.find(line => line.label === "Leave it on").run()
            compare(bedtime.chosen, 0)
            menu.show()
            verify(labels().includes("Volume"))
        }
        // The quick menu would open from it, on the pages where it is locked.
        function test_noSleepTimerWhereTheMenuIsLocked() {
            compare(Bedtimes.offer(bedtime, true, null).length, 0)
            bedtime.set(45)
            compare(Bedtimes.offer(bedtime, false, null)[0].says, "45 min")
            bedtime.set(0)
        }
        function test_anAlarmThatWouldNotRing() {
            begin()
            const says = () => menu.list.some(line => line.sign === "bell")
            bells.alarms = [{ on: false }]
            menu.showBedtime()
            verify(!says())
            bells.alarms = [{ on: false }, { on: true }]
            verify(says())
            bells.alarms = []
        }
        function test_softerLoudSounds() {
            begin()
            verify(!labels().includes("Softer loud sounds"))
            night.able = true
            compare(labels()[1], "Softer loud sounds")
            menu.list[1].run()
            verify(night.on && menu.list[1].value)
            night.able = night.on = false
        }
        function test_magnifier() {
            begin()
            verify(!labels().includes("Magnifier"))
            magnifier.offered = true
            const line = () => menu.list.find(one => one.label === "Magnifier")
            compare(line().says, "Off")
            line().change(1); line().change(1)
            compare(line().says, "200%")
            // At home it follows the remote.
            verify(!labels().includes("Look around with the arrows"))
            comes()
            tryVerify(() => labels().includes("Close New"))
            looks.clear()
            menu.list.find(one => one.label === "Look around with the arrows").run()
            compare(looks.count, 1)
            verify(!menu.open)
            magnifier.offered = false; magnifier.level = 0
        }
        SignalSpy { id: ended; target: menu; signalName: "endsAt" }
        SignalSpy { id: looks; target: menu; signalName: "lookAround" }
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
        function goTo(label) { lines().currentIndex = lines().stay = menu.list.findIndex(line => line.label === label); verify(lines().currentIndex >= 0, label) }
        readonly property var windowsHere: ({ id: "0003", name: "Windows", disk: "Disk A" })
        function test_intoWindowsWithASecondPress() {
            begin()
            verify(!labels().some(label => label.includes("Restart into")))
            menu.hide()
            device.others = [windowsHere]
            begin()
            goTo("Restart into Windows")
            keyClick(Qt.Key_Return)
            compare(device.into, [])
            compare(menu.list[lines().currentIndex].label, "Press again: Restart into Windows")
            keyClick(Qt.Key_Return)
            compare(device.into, ["0003"])
        }
        // Another line asks anew.
        function test_intoWindowsIsForgotten() {
            device.others = [windowsHere]
            begin()
            goTo("Restart into Windows")
            keyClick(Qt.Key_Return)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Up)
            keyClick(Qt.Key_Return)
            compare(device.into, [])
        }
        function test_oneOfTwoSystems() {
            device.others = [windowsHere, { id: "000A", name: "Windows (2)", disk: "Disk B" }]
            begin()
            goTo("Restart into another system")
            keyClick(Qt.Key_Return)
            compare(menu.list.slice(1).map(line => line.label + ", " + line.about), ["Restart into Windows, Disk A", "Restart into Windows (2), Disk B"])
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Return)
            keyClick(Qt.Key_Return)
            compare(device.into, ["000A"])
            keyClick(Qt.Key_Escape)
            compare(labels()[0], "Volume")
        }
        // Not under somebody's thumb, but the next time.
        function test_aDiskThatCameLate() {
            begin()
            const looks = device.looks, before = labels()
            verify(looks > 0)
            device.others = [windowsHere]
            compare(labels(), before)
            menu.hide()
            begin()
            verify(labels().includes("Restart into Windows"))
        }
        // The limits of a child end where another system starts. Nor while nobody said who is there.
        function test_notForAChild() {
            device.others = [windowsHere]
            for (const who of ["c1", ""]) {
                family.who = who
                begin()
                verify(!labels().some(label => label.includes("Restart into")), who)
                verify(labels().includes("Restart"))
                menu.hide()
            }
        }
        function test_messages() {
            begin()
            verify(!labels().includes("Messages"))
            // One that comes now has its line the next time.
            menu.messages = 2
            verify(!labels().includes("Messages"))
            menu.hide()
            begin()
            verify(labels().includes("Messages"))
            menu.hide()
            family.who = "c1"; family.child = { id: "c1", left: null, apps: [] }
            begin()
            verify(!labels().includes("Messages"))
            menu.hide()
            family.child = null; family.who = "grown"; menu.messages = 0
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
