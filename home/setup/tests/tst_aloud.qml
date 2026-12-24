// What is read aloud, and how someone who sees nothing gets to it, without a voice.
import QtQuick
import QtTest
import "../../ui"
import ".."

Item {
    id: top
    width: 100; height: 100
    // Found by its name, as the real one is.
    QtObject {
        id: aloud
        property bool on: false
        property bool able: true
        property bool offered: false
        property var heard: []
        signal said
        function speaks(language) { return language !== "ja" }
        function say(text, language) { heard = [...heard, language + ": " + text] }
        function hush() { heard = [...heard, "hush"] }
    }
    Reader { id: reader; window: top.Window.window; language: "en" }
    Keyboard { id: board }
    Lines { id: lines; width: 100; height: 100 }
    Offer { id: offer; languages: [{ id: "en", offer: "Three times." }, { id: "ja", offer: "Never." }, { id: "de", offer: "Dreimal." }]; onWanted: top.wanted++ }
    property int wanted: 0

    FocusScope {
        id: page
        property var spokenTitle: ["Sound"]
        focus: true
        Item { id: line; focus: true; property var spoken: ["Volume", "45%", "Of everything"] }
    }

    TestCase {
        name: "Aloud"
        when: windowShown
        function read(before, now) { return reader.news(before, now).join("|") }
        function test_aNewPlaceIsReadFromTheOutsideIn() {
            compare(read({ around: [], what: [] }, { around: ["Settings", "Sound"], what: ["Volume", "45%"] }), "Settings|Sound|Volume|45%")
        }
        function test_whatStaysIsNotReadAgain() {
            const at = what => ({ around: ["Settings"], what: what })
            compare(read(at(["Volume", "45%"]), at(["Volume", "50%"])), "50%")
            compare(read(at(["Volume", "45%"]), at(["Mute", "45%"])), "Mute|45%")
            compare(read(at(["Volume", "45%"]), at(["Volume", "45%"])), "")
        }
        function test_aCountdownIsReadOnce() {
            const left = n => ({ around: ["It goes back by itself: " + n], what: ["Keep it"] })
            compare(read(left(15), left(14)), "")
            compare(read({ around: ["Type 12"], what: ["Stop"] }, { around: ["Type 13"], what: ["Stop"] }), "Type 13|Stop")
        }
        function test_aLineBringsWhatOnlyTells() {
            lines.list = [{ kind: "head", label: "Networks" }, { label: "Home", kind: "choice", value: true }, { label: "Loud", kind: "slider", value: 44.6, about: "Of all" },
                { kind: "switch", label: "Calm", value: false }, { kind: "says", label: "Looking", about: "for more" }]
            const said = () => [...lines.spoken].filter(text => text).join("|")
            lines.toFirst()
            compare(said(), "Home|Chosen|Networks")
            lines.step(1)
            compare(said(), "Loud|45%|Of all")
            lines.step(1)
            compare(said(), "Calm|Switched off|Looking|for more")
        }
        function test_aHeldKeyDoesNotSkipSongs() {
            let skipped = 0
            const song = { kind: "media", change: by => skipped += by }, loud = { kind: "slider", change: by => louder += by }
            let louder = 0
            for (const held of [false, true, true]) { lines.sideways(song, 1, held); lines.sideways(loud, 1, held) }
            compare(louder, 3)
            compare(skipped, 1)
        }
        function test_aPageThatCameByItselfIsDeaf() {
            let ran = 0
            lines.list = [{ label: "Don't ask", run: () => ran++ }]
            lines.toFirst()
            lines.forceActiveFocus()
            lines.deaf = true
            keyClick(Qt.Key_Return)
            mouseClick(lines, 50, 10)
            compare(ran, 0)
            lines.deaf = false
            keyClick(Qt.Key_Return)
            compare(ran, 1)
            mouseClick(lines, 50, 10)
            compare(ran, 2)
        }
        function test_itFollowsTheRemote() {
            aloud.heard = []
            line.forceActiveFocus()
            aloud.on = true
            tryVerify(() => aloud.heard.length === 1)
            compare(aloud.heard[0], "en: Sound.\nVolume.\n45%.\nOf everything.")
            line.spoken = ["Volume", "50%", "Of everything"]
            tryVerify(() => aloud.heard.length === 2)
            compare(aloud.heard[1], "en: 50%.")
            aloud.on = false
            line.spoken = ["Volume", "55%"]
            wait(250)
            compare(aloud.heard.length, 2)
        }
        function test_whatWasTypedIsNotSaidAgain() {
            for (const secret of [true, false]) {
                board.ask({ title: "Word", secret: secret, done: () => {} })
                aloud.heard = []
                aloud.on = true
                tryCompare(aloud, "heard", ["en: Word.\nq."])
                keyClick(Qt.Key_Return)
                tryVerify(() => aloud.heard.length === 2)
                compare(aloud.heard[1], secret ? "en: 1 typed." : "en: q.")
                keyClick(Qt.Key_Right)
                tryVerify(() => aloud.heard.length === 3)
                compare(aloud.heard[2], "en: w.")
                // To see it is not to hear it.
                keyClick(Qt.Key_Menu)
                wait(250)
                compare(aloud.heard.length, 3)
                keyClick(Qt.Key_Return)
                tryVerify(() => aloud.heard.length === 4)
                compare(aloud.heard[3], secret ? "en: 2 typed." : "en: qw.")
                aloud.on = false
                board.hide()
            }
        }
        function test_notesWaitForTheirTurn() {
            line.forceActiveFocus()
            line.spoken = ["Volume"]
            aloud.heard = []
            aloud.on = true
            tryCompare(aloud, "heard", ["en: Sound.\nVolume."])
            reader.tell(["Update", "10%"], 7)
            reader.tell(["Update", "20%"], 7)
            compare(aloud.heard.length, 1)
            aloud.said()
            compare(aloud.heard.length, 2)
            compare(aloud.heard[1], "en: Update.\n10%." )
            // A press cuts it off, and then it is said again.
            line.spoken = ["Mute"]
            tryVerify(() => aloud.heard.length === 3)
            compare(aloud.heard[2], "en: Mute.")
            aloud.said()
            compare(aloud.heard[3], aloud.heard[1])
            aloud.said()
            // How far it is, is not news. That it is done is.
            reader.tell(["Update", "30%"], 7)
            compare(aloud.heard.length, 4)
            reader.busy = true
            reader.tell(["Updated", ""], 7)
            compare(aloud.heard.length, 4)
            reader.busy = false
            compare(aloud.heard[4], "en: Updated.")
            aloud.said()
            compare(aloud.heard.length, 5)
            aloud.on = false
        }
        function test_threeTimesBack() {
            top.wanted = 0
            offer.back(); offer.back(); offer.back()
            compare(top.wanted, 0) // not on this page
            offer.on = true
            offer.back(); offer.back()
            compare(top.wanted, 0)
            offer.back()
            compare(top.wanted, 1)
            offer.on = false
        }
        function test_itOffersItselfInEveryLanguageUntilAPress() {
            offer.on = true; offer.touched = false
            aloud.heard = []
            offer.wait.triggered()
            compare(aloud.heard, ["en: Three times."])
            aloud.said()
            tryVerify(() => aloud.heard.length === 2)
            compare(aloud.heard[1], "de: Dreimal.")
            compare(offer.pressed(Qt.Key_Return), true) // it silences, and chooses nothing
            offer.touched = true
            compare(offer.released(Qt.Key_Return), true)
            compare(offer.pressed(Qt.Key_Return), false)
            compare(aloud.offered, true)
            compare(aloud.heard[2], "hush")
            aloud.said()
            wait(1000)
            compare(aloud.heard.length, 3)
            offer.touched = false // the setup starts anew
            compare(offer.wait.running, false)
            offer.on = false
        }
    }
}
