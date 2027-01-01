// The installer's screens, with a stand-in for what has administrator's rights: what can be picked, what is asked
// of it, and that nothing is erased by pressing OK again and again.
import QtQuick
import QtTest
import "../../install"

Item {
    id: top
    width: 1280; height: 720
    QtObject {
        id: setup
        property var languages: ["en", "de"].map(id => ({ id: id, name: id, title: id, help: "", offer: "Offer", how: "How" }))
        property string language: "en"
        property bool rightToLeft: false
        property string edition: "tv"
        function setLanguage(id) { language = id }
    }
    QtObject { id: pads; property var buttons: ({}) }
    QtObject {
        id: aloud
        property bool on: false
        property bool able: true
        property bool offered: false
        signal said
        function speaks(language) { return true }
        function say(text, language) {}
        function hush() {}
    }
    QtObject {
        id: installer
        property var disks: []
        property string version: "1"
        property bool looking: false
        property string at: ""
        property int percent: 0
        property var asked: []
        signal looked
        signal moved
        signal done(var notes)
        signal failed(string what, string why, string detail)
        function look() { asked = [...asked, "look"]; looking = true; looked() }
        function found(...all) { disks = all; looking = false; looked() }
        function put(disk, how, language, aloud) { asked = [...asked, ["put", disk.id, how, disk.seen, language, aloud].join(" ")]; at = "writing" }
        function then(what) { asked = [...asked, what] }
    }
    function disk(id, more) { return Object.assign({ id: id, name: id, size: 1e12, has: [], parts: [], seen: "seen-" + id, why: "", other: false, locked: false, free: 1e12, beside: "old" }, more) }
    readonly property var windows: ({ has: ["Windows"], parts: [{ size: 1e8, what: "start" }, { size: 5e11, what: "Windows" }], free: 4e11, beside: "" })
    Component { id: whole; Install { visibility: Window.Windowed; width: 1280; height: 720 } }

    TestCase {
        name: "Install"
        when: windowShown
        property var window
        property var lines
        function within(item, fits) { return Array.from(item.children).map(one => fits(one) ? one : within(one, fits)).find(one => one) }
        function init() {
            setup.language = "en"; aloud.on = false
            installer.asked = []; installer.disks = []; installer.looking = false; installer.percent = 0; installer.at = ""
            window = createTemporaryObject(whole, top)
            window.unread = 50
            window.toRead = 300
            lines = within(window.contentItem, one => one.objectName === "lines")
            tryVerify(() => window.active && window.activeFocusItem)
        }
        function labels() { return lines.list.map(one => one.label) }
        function press(key) { tryVerify(() => !lines.deaf); keyClick(key) }
        function choose(label) {
            const at = labels().indexOf(label)
            verify(at >= 0, label + " in " + labels())
            lines.currentIndex = at
            press(Qt.Key_Return)
        }
        function toWhere(...disks) {
            choose("de"); choose("Install Crumpet OS")
            compare(window.page, "where")
            installer.found(...disks)
        }
        function puts() { return installer.asked.filter(one => one.startsWith("put")) }

        function test_anEmptyDisk() {
            toWhere(disk("a", {}))
            choose("Use this disk")
            compare(window.page, "check")
            verify(!labels().some(one => one.includes("erased")))
            press(Qt.Key_Return)
            compare(window.page, "work")
            compare(puts(), ["put a whole seen-a de false"])
            // Nobody gets out of this page, and a second one is not begun.
            press(Qt.Key_Escape); press(Qt.Key_Return)
            compare(window.page, "work")
            compare(puts().length, 1)
            installer.done([])
            compare(window.page, "done")
            choose("Restart")
            compare(installer.asked[installer.asked.length - 1], "restart")
            compare(window.heading, "Take out the stick now")
        }
        function test_okAgainAndAgainErasesNothing() {
            toWhere(disk("a", Object.assign({}, windows, { beside: "room" })))
            // On the whole disk, as there is no other way here. Then back and forth between two pages.
            for (let at = 0; at < 6; at++) { press(Qt.Key_Return); if (installer.looking) installer.found(...installer.disks) }
            compare(puts(), [])
        }
        function test_aSecondPressAnswersNoPageThatNobodyHasSeen() {
            toWhere(disk("a", {}))
            window.unread = 1000
            press(Qt.Key_Return); keyClick(Qt.Key_Return)
            compare(window.page, "check")
            compare(puts(), [])
            press(Qt.Key_Return)
            compare(puts().length, 1)
        }
        function test_erasingSaysWhatGoes() {
            toWhere(disk("a", windows), disk("b", {}))
            choose("Use the whole disk")
            compare(window.heading, "Erase this disk?")
            verify(labels().includes("Will be erased: Windows"))
            compare(lines.list.find(one => one.label.startsWith("Other disks")).about, "b, 1 TB")
            compare(window.piecesThen(window.disk, "whole").map(one => one.name), ["Crumpet OS"])
            choose("Erase and install")
            compare(puts(), ["put a whole seen-a de false"])
        }
        function test_besideComesFirstAndErasesNothing() {
            toWhere(disk("a", Object.assign({}, windows, { locked: true })))
            press(Qt.Key_Return)
            compare(window.heading, "Ready to install")
            verify(labels().includes("Stays as it is: Windows") && labels().includes("Have your BitLocker key at hand"))
            compare(window.piecesNow(window.disk).map(one => one.name), ["Windows", "Free"])
            compare(window.piecesThen(window.disk, "beside").map(one => one.name), ["Windows", "Crumpet OS"])
            press(Qt.Key_Return)
            compare(puts(), ["put a beside seen-a de false"])
            installer.done(["order"])
            verify(labels().includes("If something else starts") && labels().includes("To start Windows"))
        }
        function test_filesOfAnUnknownKindAreSomethingToLose() {
            toWhere(disk("a", { other: true, parts: [{ size: 1e12, what: "other" }] }))
            choose("Use the whole disk")
            verify(window.careful)
            verify(labels().includes("Will be erased: other files"))
        }
        function test_whatCannotBeUsedIsShownAndCannotBePicked_data() {
            return ["outside", "locked", "small", "used", "elsewhere"].map(why => ({ tag: why }))
        }
        function test_whatCannotBeUsedIsShownAndCannotBePicked(row) {
            toWhere(disk("a", { why: row.tag }))
            const line = lines.list.find(one => one.label === "a, 1 TB")
            verify(line && line.about && !line.run)
            press(Qt.Key_Return)            // "Look again", the only one
            compare(installer.asked, ["look", "look"])
        }
        function test_trying() {
            choose("en"); choose("Try it first")
            verify(window.about.includes("once more")) // There is time to read it before the screen goes dark.
            compare(installer.asked, [])
            tryCompare(installer, "asked", ["try"])
            installer.failed("try", "try", "")
            verify(window.trouble !== "" && labels().includes("Turn off"))
        }
        function test_aFailureLeadsBackToTheDisks() {
            toWhere(disk("a", {}))
            choose("Use this disk"); press(Qt.Key_Return)
            installer.failed("put", "write", "no space")
            compare(window.page, "failed")
            compare(lines.list[lines.list.length - 1].about, "no space")
            press(Qt.Key_Return)
            compare(window.page, "where")
            // Chosen anew, as the disk is another one now.
            compare(installer.asked.filter(one => one === "look").length, 2)
        }
        function test_everyReasonHasWords() {
            const other = window.reason("lost")
            for (const why of ["bad", "write", "changed", "stick", "twice", "changing"]) verify(window.reason(why) !== other, why)
            for (const why of ["room", "old"]) verify(window.whyNotBeside({ has: [], beside: why }))
        }
    }
}
