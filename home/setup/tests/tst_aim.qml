// What the magnifier looks at.
import QtQuick
import QtTest
import "../../ui/aim.mjs" as Aim

Item {
    id: top
    width: 1920; height: 1080
    readonly property var whole: ({ width: 1920, height: 1080 })
    Item {
        id: page
        anchors.fill: parent
        property bool chosen: false
        Item { property bool chosen: true; visible: false }
        Row {
            Repeater {
                id: keys
                model: 3
                Item { required property int index; property bool chosen: index === 1; width: 10; height: 10 }
            }
        }
    }
    TestCase {
        name: "Aim"
        function test_small() {
            const at = Aim.middle({ x: 900, y: 500, width: 100, height: 40 }, top.whole, 2, false)
            compare(at.x, 950); compare(at.y, 520)
        }
        // KWin goes no further than the edge, and what is said has to lie in what is seen.
        function test_edge() {
            const at = Aim.middle({ x: 0, y: 1040, width: 100, height: 40 }, top.whole, 2, false), part = Aim.part(at, top.whole, 2)
            compare(part.x, 0); compare(part.y, 540); compare(part.width, 960); compare(part.height, 540)
        }
        // Too wide for what is seen: where its words begin is in it, on the right in Arabic.
        function test_wide() {
            const line = { x: 300, y: 500, width: 1400, height: 80 }
            let part = Aim.part(Aim.middle(line, top.whole, 2, false), top.whole, 2)
            verify(part.x < 300 && part.x > 200)
            part = Aim.part(Aim.middle(line, top.whole, 2, true), top.whole, 2)
            verify(part.x + part.width > 1700 && part.x + part.width < 1800)
        }
        function test_aWholePage() {
            const at = Aim.middle({ x: 0, y: 0, width: 1920, height: 1080 }, top.whole, 2, false)
            compare(at.x, 960); compare(at.y, 540)
        }
        function test_whatTheRemoteIsOn() {
            compare(Aim.chosen(page), keys.itemAt(1))
            compare(Aim.chosen(keys.itemAt(1)), keys.itemAt(1))
            compare(Aim.chosen(keys.itemAt(0)), keys.itemAt(0))
            compare(Aim.chosen(null), null)
        }
    }
}
