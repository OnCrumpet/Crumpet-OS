// The window that formats sticks, with a stand-in for what does it.
import QtQuick
import QtTest
import "../format"

Item {
    id: top
    width: 560; height: 560
    QtObject {
        id: drives
        property var asked: []
        signal found(bool worked, var list)
        signal formatted(string trouble)
        function look() {}
        function format(id, kind, name) { asked = [...asked, [id, kind, name].join("/")] }
    }
    Component { id: made; Format { anchors.fill: parent } }
    SignalSpy { id: closes; signalName: "done" }

    TestCase {
        name: "Format"
        when: windowShown
        property var page
        readonly property var stick: ({id: "sdb:7", model: "Maker Stick", parts: [{label: "HOLIDAYS", size: 32e9}], size: 32e9, locked: false, devices: ["/dev/sdb", "/dev/sdb1"]})
        readonly property var card: ({id: "sdc:8", model: "Maker Card", parts: [], size: 64e9, locked: true, devices: ["/dev/sdc"]})
        readonly property var large: ({id: "sdd:9", model: "Maker Disk", parts: [], size: 4e12, locked: false, devices: ["/dev/sdd"]})
        function open(given) {
            drives.asked = []
            page = createTemporaryObject(made, top, given ?? {})
            verify(page)
            closes.target = page
            closes.clear()
        }
        function part(name) { const found = findChild(page, name); verify(found, name); return found }
        // Where it is settles only once everything has its place.
        function press(name) { tryCompare(part(name), "visible", true); waitForPolish(part(name).Window.window); mouseClick(part(name)) }

        function test_nothingIsChosenForThePerson() {
            open()
            drives.found(true, [stick])
            compare(page.chosen, "")
            verify(!part("next").enabled)
            press("drive sdb:7")
            press("next")
            compare(page.step, "sure")
            verify(part("said").text.includes("HOLIDAYS") && part("said").text.includes("Maker Stick"))
            compare(drives.asked, [])
            press("erase")
            compare(drives.asked, ["sdb:7/exfat/"])
            compare(page.step, "working")
            page.back()
            compare(closes.count, 0)
            drives.formatted("")
            compare(page.step, "worked")
            press("no")
            compare(closes.count, 1)
        }
        function test_enterDoesNotErase() {
            open()
            drives.found(true, [stick])
            press("drive sdb:7")
            press("next")
            tryVerify(() => part("no").activeFocus)
            keyClick(Qt.Key_Return)
            compare(page.step, "choose")
            compare(drives.asked, [])
        }
        function test_fromTheListOfDevices() {
            open({wanted: "/dev/sdb1"})
            drives.found(true, [stick, large])
            compare(page.chosen, "sdb:7")
            open({wanted: "/dev/sda2"})
            drives.found(true, [stick])
            compare(page.chosen, "")
            open({wanted: "/dev/sdc"})
            drives.found(true, [card])
            compare(page.chosen, "")
        }
        function test_pulledOutBeforeTheAnswer() {
            open({wanted: "/dev/sdb"})
            drives.found(true, [stick, large])
            press("next")
            // Another one in the same port has another number.
            drives.found(true, [Object.assign({}, stick, {id: "sdb:12"}), large])
            compare(page.step, "choose")
            compare(page.chosen, "")
            compare(drives.asked, [])
        }
        function test_allThatIsLostIsNamed() {
            const disk = Object.assign({}, stick, {parts: [{label: "TRANSFER", size: 1e12}, {label: "", size: 5e11}]})
            open({wanted: "/dev/sdb1"})
            drives.found(true, [disk])
            press("next")
            const lines = part("said").text.split("\n")
            verify(lines.some(line => line.startsWith("TRANSFER · 1")) && lines.some(line => line.startsWith("Part without a name · 500")), part("said").text)
        }
        function test_twoThatLookTheSame() {
            open({wanted: "/dev/sdb"})
            const twin = Object.assign({}, stick, {id: "sde:10", devices: ["/dev/sde"]})
            drives.found(true, [stick, twin])
            press("next")
            verify(!part("erase").enabled && part("said").text.includes("Unplug"))
            drives.found(true, [stick])
            verify(part("erase").enabled && !part("said").text.includes("Unplug"))
        }
        function test_aLockedOne() {
            open()
            drives.found(true, [card])
            verify(!part("drive sdc:8").enabled)
        }
        function test_kindAndName() {
            open({wanted: "/dev/sdb"})
            drives.found(true, [stick])
            part("which").currentIndex = 1
            part("label").forceActiveFocus()
            for (const letter of "Car/radio, 12345") keyClick(letter)
            compare(part("label").text, "Carradio 12")
            press("next")
            press("erase")
            compare(drives.asked, ["sdb:7/fat/Carradio 12"])
        }
        function test_noOldKindForAVeryLargeOne() {
            open({wanted: "/dev/sdd"})
            drives.found(true, [large])
            compare(part("which").count, 2)
            part("which").currentIndex = 1
            press("next")
            press("erase")
            compare(drives.asked, ["sdd:9/ext4/"])
        }
        function test_eachTroubleHasItsWords() {
            open()
            const said = []
            for (const trouble of ["gone", "busy", "locked", "failed"]) {
                drives.formatted(trouble)
                compare(page.step, "failed")
                said.push(part("said").text)
            }
            compare(new Set(said).size, 4)
            press("no")
            compare(page.step, "choose")
            drives.found(true, [stick])
            verify(!part("drive sdb:7").checked)
            press("drive sdb:7")
            verify(part("drive sdb:7").checked)
            drives.found(true, [stick, large])
            part("drive sdd:9").clicked()
            compare(page.chosen, "sdd:9")
            drives.formatted("failed")
            page.back()
            verify(!part("drive sdd:9").checked && !part("drive sdb:7").checked)
        }
    }
}
