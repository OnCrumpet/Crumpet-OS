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
        signal back
        property var plan: ({})
        property var more: ({})
        function look(how) { asked = [...asked, "look"]; more = how; looking = true; looked() }
        function found(...all) { disks = all; looking = false; looked() }
        function put(disk, how, language, aloud, extra) { more = extra; asked = [...asked, ["put", disk.id, how, disk.seen, language, aloud].join(" ")]; at = "writing" }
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
            installer.plan = {}
            window = createTemporaryObject(whole, top)
            installer.found(); installer.asked = []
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
            const ways = () => lines.list.find(one => one.label === "To start Windows").about
            verify(ways().startsWith("In Crumpet OS, hold Home") && ways().includes("start menu"))
            setup.edition = "desk"
            verify(ways().startsWith("In Crumpet OS, open “Restart into another system”") && ways().includes("start menu"))
            setup.edition = "phone"
            verify(ways().startsWith("Choose it in the device's start menu"))
            setup.edition = "tv"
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
        readonly property var two: ({ has: ["Windows"], parts: [{ uuid: "s", size: 1e8, what: "start", files: "vfat", label: "" }, { uuid: "w", size: 5e11, what: "Windows", files: "ntfs", label: "System" }, { uuid: "g", size: 3e11, what: "Windows", files: "ntfs", label: "Games" }], free: 1e9, beside: "room" })
        function open(...labels) { for (const label of labels) choose(label) }
        function test_nobodyIsAskedAboutWhatIsAdvanced() {
            toWhere(disk("a", {}))
            choose("Use this disk"); press(Qt.Key_Return)
            compare(installer.more, {})
        }
        function test_aMarkedPartitionGoesAndTheOthersStay() {
            toWhere(disk("a", two))
            open("Advanced", "Delete partitions", "Games, ntfs, 300 GB")
            press(Qt.Key_Escape); press(Qt.Key_Escape)
            compare(window.page, "where")
            compare(installer.more.remove, ["g"])
            installer.found(disk("a", Object.assign({}, two, { free: 3.01e11, beside: "" })))
            verify(lines.list.find(one => one.label === "Next to Windows").danger)
            compare(lines.list.find(one => one.label === "Advanced").about, "Delete partitions: Marked: 1")
            choose("Next to Windows")
            compare(window.heading, "Delete these partitions?")
            compare(lines.list.find(one => one.label.startsWith("Will be deleted")).about, "Games, ntfs, 300 GB")
            verify(labels().includes("Stays as it is: Windows"))
            compare(labels()[lines.currentIndex], "Choose something else") // OK once too often deletes nothing.
            choose("Delete and install")
            compare(puts(), ["put a beside seen-a de false"])
            compare(installer.more, { remove: ["g"] })
        }
        function test_whatIsMarkedForDeletingDoesNotStay() {
            toWhere(disk("a", { has: ["Windows", "Linux"], parts: [{ uuid: "w", size: 5e11, what: "Windows", label: "" }, { uuid: "l", size: 3e11, what: "Linux", label: "" }], free: 3e11, beside: "" }))
            window.want("remove", ["l"])
            choose("Next to Windows")
            verify(labels().includes("Stays as it is: Windows"))
        }
        function test_whoeverDeletesWhatStartsWindowsIsTold() {
            toWhere(disk("a", Object.assign({}, two, { beside: "" })))
            window.want("remove", ["s", "g"])
            choose("Next to Windows")
            verify(labels().includes("May no longer start: Windows") && !labels().includes("Stays as it is: Windows"))
            choose("Delete and install"); installer.done([])
            verify(!labels().includes("To start Windows"))
        }
        function test_marksOnAnotherDiskOrLongGoneAreNotSent() {
            const other = Object.assign({}, two, { parts: [{ uuid: "x", size: 3e11, what: "Linux", label: "" }], beside: "" })
            toWhere(disk("a", Object.assign({}, two, { beside: "" })), disk("b", other))
            window.want("remove", ["g", "x"])
            choose("Next to Windows"); choose("Delete and install")
            compare(installer.more, { remove: ["g"] })
            installer.failed("put", "write", "")
            choose("Choose a disk again")
            installer.found(disk("a", Object.assign({}, two, { parts: two.parts.slice(0, 2), beside: "" })), disk("b", other))
            compare(window.wants.remove, ["x"])
        }
        function test_lookingAgainKnowsWhatWasChosen() {
            toWhere(disk("a", { why: "small" }))
            window.want("outside", true)
            choose("Look again")
            compare(installer.more, { remove: [], outside: true })
        }
        function test_theWholeDiskNeedsNoMarks() {
            toWhere(disk("a", two))
            window.want("remove", ["g"])
            choose("Use the whole disk"); choose("Erase and install")
            compare(installer.more, {})
        }
        function type(text) { for (const one of text) keyClick(one); keyClick(Qt.Key_Return) }
        function test_aPassphraseIsTypedTwice() {
            toWhere(disk("a", {}))
            open("Advanced", "A passphrase at every start")
            type("two words"); type("two wordz")
            compare(window.wants.passphrase, "")
            verify(window.trouble !== "")
            choose("A passphrase at every start")
            type("two words"); type("two words")
            compare(window.wants.passphrase, "two words")
            compare(window.trouble, "")
            choose("A passphrase at every start") // Off again.
            compare(window.wants.passphrase, "")
        }
        function test_whatWasChosenIsSaidAndTaken() {
            toWhere(disk("a", {}))
            open("Advanced", "Show the start menu", "Disks plugged in from outside", "Space for your files")
            compare(window.page, "room")
            choose("At most 64 GB")
            press(Qt.Key_Escape)
            compare(installer.more, { remove: [], outside: true })
            installer.found(disk("a", {}))
            choose("Use this disk")
            compare(lines.list.find(one => one.label === "Advanced").about, "Disks plugged in from outside\nSpace for your files: At most 64 GB\nDoes not start by itself\nShows the start menu")
            press(Qt.Key_Return)
            compare(installer.more, { outside: true, files: 64, first: false, menu: 5 })
            compare(window.piecesThen(window.disk, "whole").map(one => [one.name, one.size]), [["Crumpet OS", 78e9], ["Free", 922e9]])
        }
        function test_aDiskFromOutsideStartsByItselfOnlyIfAsked() {
            installer.plan = { format: 1, outside: true }
            toWhere(disk("a", {}))
            installer.found(disk("a", {}))
            compare(window.wants.first, false)
            open("Advanced", "Start Crumpet OS by itself")
            press(Qt.Key_Escape); installer.found(disk("a", {}))
            choose("Use this disk"); press(Qt.Key_Return)
            compare(installer.more, { outside: true, first: true })
        }
        function test_whatIsInTheWayOfGoingNextToItIsSaid() {
            toWhere(disk("a", { beside: "ours", has: ["Windows"] }))
            verify(lines.list.some(one => (one.about || "").startsWith("Crumpet OS, or a part of it")))
        }
        function test_afterTheTerminalTheDisksAreLookedAtAgain() {
            toWhere(disk("a", {}))
            open("Advanced", "Open a terminal")
            installer.asked = []; installer.back()
            compare(installer.asked, ["look"])
        }
        function test_aStickThatWasPreparedOnlyBeginsThere() {
            installer.plan = { format: 1, language: "de", how: "whole", disk: { serial: "S2" }, files: 64, first: "no", options: "a\nb", passphrase: "x" }
            installer.looking = true; installer.found()
            compare(setup.language, "de")
            compare(window.more("whole"), { files: 64 })
            choose("de"); choose("Install Crumpet OS")
            installer.found(disk("a", windows), disk("b", Object.assign({}, windows, { serial: "S2" })))
            const before = () => lines.list.filter(one => one.about && one.about.startsWith("You chose this before."))
            compare(lines.currentIndex, lines.list.indexOf(before()[0]))
            // Two that say the same of themselves: nobody knows which one was meant.
            installer.found(disk("b", { serial: "S2" }), disk("c", { serial: "S2" }))
            compare(before().length, 0)
            installer.found(disk("a", windows), disk("b", Object.assign({}, windows, { serial: "S2" })))
            press(Qt.Key_Return)
            compare([window.page, window.disk.id, window.how], ["check", "b", "whole"])
            press(Qt.Key_Return)
            compare(puts(), [])
        }
        function test_aPreparedStickDoesNotOverruleAPersonAndLooksAgain() {
            choose("de"); window.open("language"); choose("en"); window.open("where")
            installer.plan = { format: 1, language: "de", outside: true }
            installer.asked = []; installer.found(disk("a", {}))
            compare(setup.language, "en")
            compare(installer.asked, ["look"])
            compare(installer.more, { remove: [], outside: true })
        }
        // A list that comes from the program itself is not an array to QML.
        property list<string> marked: ["G"]
        function test_aPreparedStickCanMarkPartitions() {
            installer.plan = { format: 1, remove: marked }
            toWhere(disk("a", windows))
            compare(installer.more, { remove: ["g"], outside: false })
        }
        function test_norWhoeverHasPressedSomethingOnTheFirstPage() {
            installer.looking = true
            press(Qt.Key_Down); press(Qt.Key_Up)
            installer.plan = { format: 1, language: "de" }; installer.found()
            compare(setup.language, "en")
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
