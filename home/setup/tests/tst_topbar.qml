// The ways at the top: the remote stays where it is while something plays, ends or goes on to another song.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    property string went
    QtObject { id: device; property real size: 1; property bool contrast: false; property bool calm: true; property string time: "12:30"; property string date: "Friday, 25 December"; property string update; property int updateDone }
    QtObject { id: family; property var children: [] }
    QtObject { id: network; property string kind: "cable"; property int strength }
    QtObject { id: sound; property bool muted: false; property bool works: true }
    QtObject { id: bells; property var glance: ({}) }
    QtObject { id: playing; property bool plays: false; property var now: ({}) }
    QtObject { id: pads; property var buttons: ({}) }
    QtObject { id: windows; property bool atHome: true }
    Item { id: other }
    TopBar { id: bar; at: "settings"; width: parent.width; focus: true; onWanted: what => top.went = what }

    TestCase {
        name: "TopBar"
        when: windowShown
        function press() { top.went = ""; keyClick(Qt.Key_Return); return top.went }
        function cleanup() { bar.at = "settings"; wait(0) }
        function init() { device.size = 1; top.width = 1920; playing.plays = false; playing.now = {}; bar.forceActiveFocus(); compare(press(), "settings") }
        function test_theRemoteStaysWhereItIs() {
            playing.now = { title: "One" }
            playing.plays = true
            compare(press(), "settings")
            keyClick(Qt.Key_Left)
            compare(press(), "sound")
            playing.now = { title: "Another" }
            compare(press(), "sound")
            playing.plays = false
            compare(press(), "sound")
            keyClick(Qt.Key_Right)
        }
        function test_whatPlaysCanEndUnderIt() {
            playing.now = { title: "One" }
            playing.plays = true
            for (let i = 0; i < 5; i++) keyClick(Qt.Key_Left)
            compare(press(), "playing")
            playing.now = { title: "Another" }
            compare(press(), "playing")
            // It may only be loading, and the remote is still on it.
            playing.plays = false
            playing.now = {}
            compare(press(), "playing")
            compare(bar.heard, "Another")
            const drawn = name => { let found = false; const look = one => { for (const child of one.children) { if (child.name === name && child.visible) found = true; look(child) } }; look(bar); return found }
            verify(drawn("pause") && !drawn("music"))
            playing.now = { title: "Another" }
            playing.plays = true
            compare(press(), "playing")
            playing.plays = false
            keyClick(Qt.Key_Right)
            compare(press(), "ask")
            tryVerify(() => !bar.buttons.some(b => b.what === "playing"))
            compare(press(), "ask")
            for (let i = 0; i < 3; i++) keyClick(Qt.Key_Right)
        }
        function test_theBellIsThereForWhatNobodyRead() {
            // It comes while the remote is further on, which stays where it is.
            bar.messages = 2
            compare(press(), "settings")
            for (let i = 0; i < 3; i++) keyClick(Qt.Key_Left)
            compare(press(), "messages")
            bar.messages = 0
            compare(press(), "ask")
            for (let i = 0; i < 3; i++) keyClick(Qt.Key_Right)
        }
        function test_aShortTitleIsLargeAgain() {
            top.width = 1200 // As wide as a TV is with the largest letters.
            playing.now = { title: "Jazz London" }
            playing.plays = true
            const title = () => { let found = null; const look = one => { for (const child of one.children) { if (child.text === "Jazz London") found = child; look(child) } }; look(bar); return found }
            other.forceActiveFocus()
            tryVerify(() => title() !== null)
            const large = title().font.pixelSize
            bar.forceActiveFocus()
            tryVerify(() => title().font.pixelSize < large)
            other.forceActiveFocus()
            tryCompare(title().font, "pixelSize", large)
            bar.forceActiveFocus()
            top.width = 1920
        }
        function test_theDateShowsFromBothSides() {
            const date = () => { let found = null; const look = one => { for (const child of one.children) { if (child.text === device.date) found = child; look(child) } }; look(bar); return found }
            verify(date().visible)
            bar.LayoutMirroring.enabled = true
            bar.LayoutMirroring.childrenInherit = true
            verify(date().visible)
            keyClick(Qt.Key_Right)
            compare(press(), "sound")
            playing.plays = true
            compare(press(), "sound")
            keyClick(Qt.Key_Left)
            compare(press(), "settings")
            bar.LayoutMirroring.enabled = false
        }
        /// From the tiles it is always the same one, whatever plays and wherever the remote was before.
        function test_upLeadsToFindSomething() {
            for (const plays of [false, true]) {
                playing.now = { title: "One" }
                playing.plays = plays
                keyClick(Qt.Key_Right)
                bar.toFirst()
                compare(press(), "ask")
            }
            playing.plays = false
            for (let i = 0; i < 3; i++) keyClick(Qt.Key_Right)
            compare(press(), "settings")
        }
        // Its word stands there, also with large letters: nobody guesses what a magnifying glass is for.
        function test_findSomething() {
            for (let i = 0; i < 3; i++) keyClick(Qt.Key_Left)
            compare(press(), "ask")
            const words = () => { let found = 0; const look = one => { for (const child of one.children) { if (child.text === "Find something" && child.visible) found++; look(child) } }; look(bar); return found }
            compare(words(), 1)
            keyClick(Qt.Key_Right)
            compare(words(), 1)
            // The title of what plays needs the room.
            playing.now = { title: "One" }
            playing.plays = true
            tryVerify(() => words() === 0)
            playing.plays = false
            playing.now = {}
            tryVerify(() => words() === 1)
            top.width = 1200
            // The word of the button that the remote is on needs the room.
            tryVerify(() => words() === 0)
            keyClick(Qt.Key_Left)
            compare(press(), "ask")
            compare(words(), 1)
            bar.focus = false
            compare(words(), 1)
            playing.now = { title: "One" }
            playing.plays = true
            tryVerify(() => words() === 0)
            playing.plays = false
            playing.now = {}
            tryVerify(() => words() === 1)
            // So does an update there. With letters of the usual size there is room for both.
            for (const update of ["restart", "installing"]) {
                device.update = update
                tryVerify(() => words() === 0)
                top.width = 1920
                tryVerify(() => words() === 1)
                top.width = 1200
            }
            device.update = ""
            tryVerify(() => words() === 1)
            bar.focus = true
            bar.forceActiveFocus()
            for (let i = 0; i < 3; i++) keyClick(Qt.Key_Right)
        }
        // Read aloud, the button with a word on it says that word once.
        function test_saysItsNameOnce() {
            const said = () => { let found = null; const look = one => { for (const child of one.children) { if (child.activeFocus && child.spoken) found = child.spoken; look(child) } }; look(bar); return found }
            for (let i = 0; i < 3; i++) keyClick(Qt.Key_Left)
            compare(press(), "ask")
            compare(said().filter(word => word), ["Find something"])
            for (let i = 0; i < 3; i++) keyClick(Qt.Key_Right)
        }
    }
}
