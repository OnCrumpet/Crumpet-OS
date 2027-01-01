// Who has the remote's keys while somebody looks around over an app.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    QtObject { id: windows; property string front: "film" }
    QtObject { id: place; property bool rightToLeft: false }
    QtObject { id: pads; property var buttons: ({}) }
    QtObject { id: device; property bool contrast: false; property real size: 1 }
    QtObject { id: pointer; property bool on: false; property point at; function put(x, y) { at = Qt.point(x, y) } }
    QtObject { id: magnifier; property int level: 2; property real zoom: 2 }
    QtObject { id: keys; property bool resting: false; property var holder: null; signal taken(var whose); function take(whose) { holder = whose; taken(whose) } }
    Window { id: home; width: 1920; height: 1080 }
    Window { id: menu; width: 640; height: 1080 }
    Magnified { id: glass }

    TestCase {
        name: "Magnified"
        when: windowShown
        function cleanup() { glass.from = null; glass.covered = false; magnifier.level = 2; keys.resting = false; glass.stop(); keys.take(null) }
        function begin() { glass.begin(); compare(keys.holder, glass); verify(glass.moving) }
        function test_okGivesTheKeysBack() {
            begin()
            glass.end()
            tryCompare(keys, "holder", null)
        }
        // The remote would be dead on the home screen.
        function test_homeGivesThemBackToo() {
            begin()
            glass.from = home
            verify(!glass.moving)
            tryCompare(keys, "holder", null)
        }
        function test_switchedOff() {
            begin()
            magnifier.level = 0
            tryCompare(keys, "holder", null)
        }
        // But what took them keeps them.
        function test_theMenuKeepsThem() {
            begin()
            glass.covered = true
            glass.from = menu
            keys.take(menu)
            verify(!glass.moving)
            wait(500)
            compare(keys.holder, menu)
        }
        function test_notAtHome() {
            glass.from = home
            glass.begin()
            compare(keys.holder, null)
        }
        // A pointer that moves would light it.
        function test_aDarkScreenIsLeftAlone() {
            glass.go(600, 300, false)
            const was = pointer.at.x + " " + pointer.at.y // a point itself would change along
            keys.resting = true
            windows.front = "other"
            glass.from = home
            wait(300)
            compare(pointer.at.x + " " + pointer.at.y, was)
            windows.front = "film"
        }
    }
}
