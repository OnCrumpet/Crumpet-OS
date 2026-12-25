// The TV's settings, with stand-ins for what only a real device has: that the keys get to a line.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    // Found by their names, as the real ones are.
    QtObject { id: sound; property bool works: true; property bool muted: false; property real volume: 40; property var outputs: []; function step(by) { volume += by } function mute() { muted = !muted } }
    QtObject { id: music; property bool able: true; property bool on: true; property int volume: 50 }
    QtObject { id: device; property real size: 1; property bool contrast: false; property bool calm: true; property var modes: []; property bool clicks: true; property string update; property var added: []; property string version; property string heldBack; property string automatic; property string previous; property bool erasing: false; property bool trial: false; property string updateSays; property string looked; property string updateVersion; property int updateDone; function readPicture() {} function readSystem() {} function regions() { return [] } }
    QtObject { id: startup; property bool able: true; property bool on: true }
    QtObject { id: network; property string kind: "cable"; property string name; property string address; property bool hasWifi: false; property bool wifiOn: false; function look() {} signal couldNotJoin(string name, string why, bool wrongPassword) }
    QtObject { id: bluetooth; property bool able: false; property var devices: []; function look(on) {} signal asks(string kind, string name, string code); signal couldNotConnect(string name, string why) }
    QtObject { id: family; property bool works: false; property bool canPin: false; property var children: [] }
    QtObject { id: systemPin; property bool can: true; property bool on: false; function look() {} }
    QtObject { id: place; property bool rightToLeft: false; property string language; property string country; property string keyboard }
    QtObject { id: aloud; property bool on: false; property bool able: false }
    QtObject { id: windows; property bool atHome: true }
    QtObject { id: tv; property bool able: false; function ask() {} }
    SettingsPage { id: page; anchors.fill: parent }
    SignalSpy { id: wants; target: page; signalName: "wantsPin" }
    SignalSpy { id: changes; target: page; signalName: "changesPin" }
    SignalSpy { id: ends; target: page; signalName: "endsPin" }

    TestCase {
        name: "Settings"
        when: windowShown
        function cleanup() { place.rightToLeft = false }
        function test_leftAndRightMoveASlider() {
            for (const mirrored of [false, true]) {
                place.rightToLeft = mirrored
                sound.volume = 40
                page.show("sound")
                keyClick(Qt.Key_Right)
                compare(sound.volume, 45)
                keyClick(Qt.Key_Left)
                keyClick(Qt.Key_Left)
                compare(sound.volume, 35)
            }
        }
        function press(sign) {
            const at = page.lines.findIndex(line => line.sign === sign)
            verify(at >= 0)
            page.lines[at].run()
        }
        function test_thePinOfTheSystem() {
            device.update = "idle"
            page.show("system")
            systemPin.on = false
            verify(!page.lines.some(line => line.sign === "keyboard"))
            press("lock")
            compare([wants.count, changes.count, ends.count].join(), "1,0,0")
            systemPin.on = true
            press("lock")
            compare([wants.count, changes.count, ends.count].join(), "1,0,1")
            press("keyboard")
            compare([wants.count, changes.count, ends.count].join(), "1,1,1")
        }
        function test_theTextSizeToo() {
            page.show("picture")
            keyClick(Qt.Key_Right)
            compare(device.size, 1.1)
        }
        // The home screen's music has a volume of its own, which is there only while the music is on.
        function test_theMusicHasItsOwnVolume() {
            page.show("sound")
            for (const key of [Qt.Key_Down, Qt.Key_Down]) keyClick(key)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Right)
            compare(music.volume, 55)
            compare(sound.volume, 40)
        }
        function test_theSoundWhenItStartsCanBeTurnedOff() {
            page.show("sound")
            const line = () => page.lines.find(line => line.label === "Sound when it starts")
            for (const on of [false, true]) {
                line().run()
                compare(startup.on, on)
                compare(line().value, on)
            }
            compare(device.clicks, true)
            compare(music.on, true)
            startup.able = false
            verify(!line())
            startup.able = true
        }
        // On any other line the arrow towards the sections goes back to them, and the other one stays.
        function test_oneArrowLeavesTheOtherLines() {
            for (const mirrored of [false, true]) {
                place.rightToLeft = mirrored
                const towards = mirrored ? Qt.Key_Right : Qt.Key_Left, away = mirrored ? Qt.Key_Left : Qt.Key_Right
                page.show("sound")
                keyClick(Qt.Key_Down)
                keyClick(away)
                // Up is still the volume's line.
                keyClick(Qt.Key_Up)
                compare(page.section, "sound")
                keyClick(Qt.Key_Down)
                keyClick(towards)
                keyClick(Qt.Key_Up)
                verify(page.section !== "sound")
            }
            compare(sound.volume, 40)
        }
        function init() { sound.volume = 40; device.size = 1 }
    }
}
