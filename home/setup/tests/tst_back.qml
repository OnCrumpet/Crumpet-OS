// Back on the home screen returns to the app one came from.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    property string went
    // Found by their names, as the real ones are.
    QtObject { id: apps; property var home: [{ id: "a", name: "A" }]; property var others: []; property var tools: []; property var starting: ({}); function arrived() {} function pictureOf(id) { return "" } }
    QtObject { id: windows; property var open: [{ id: "a", window: "first", name: "A" }, { id: "b", window: "second", name: "B" }]; function goTo(window) { top.went = window } function windowOf(id) { return "" } }
    QtObject { id: device; property real size: 1; property bool contrast: false; property bool calm: true; property bool showTools: false; property bool suggests: false; property var news: ({}); property string machine }
    QtObject { id: pads; property var buttons: ({}) }
    HomePage { id: page; anchors.fill: parent; focus: true }

    TestCase {
        name: "Back"
        when: windowShown
        function test_backReturnsToTheApp() {
            page.toStart()
            compare(page.at, "home")
            keyClick(Qt.Key_Escape)
            compare(top.went, "first")
        }
    }
}
