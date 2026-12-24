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
    QtObject { id: device; property real size: 1; property bool contrast: false; property bool calm: true; property var modes: []; property bool clicks: true; function readPicture() {} function readSystem() {} function regions() { return [] } }
    QtObject { id: network; property string kind: "cable"; property string name; property string address; property bool hasWifi: false; property bool wifiOn: false; function look() {} signal couldNotJoin(string name, string why, bool wrongPassword) }
    QtObject { id: bluetooth; property bool able: false; property var devices: []; function look(on) {} signal asks(string kind, string name, string code); signal couldNotConnect(string name, string why) }
    QtObject { id: family; property bool works: false; property bool canPin: false; property var children: [] }
    QtObject { id: place; property bool rightToLeft: false; property string language; property string country; property string keyboard }
    QtObject { id: aloud; property bool on: false; property bool able: false }
    QtObject { id: windows; property bool atHome: true }
    QtObject { id: tv; property bool able: false; function ask() {} }
    SettingsPage { id: page; anchors.fill: parent }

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
