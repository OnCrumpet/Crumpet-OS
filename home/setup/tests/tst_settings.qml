// The TV's settings, with stand-ins for what only a real device has: that the keys get to a line.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    // Found by their names, as the real ones are.
    QtObject { id: sound; property bool works: true; property bool muted: false; property real volume: 40; property var outputs: []; function step(by) { volume += by } function mute() { muted = !muted } }
    QtObject { id: night; property bool able: true; property bool on: false }
    QtObject { id: magnifier; property bool able: true; property bool offered: false; property int level: 0 }
    QtObject { id: music; property bool able: true; property bool on: true; property int volume: 50 }
    QtObject { id: device; property string messages: "film"; property real size: 1; property bool contrast: false; property bool calm: true; property var modes: []; property string behind; function clearBehind() { behind = "" } property bool clicks: true; property string update; property var added: []; property string version; property string heldBack; property string automatic; property string previous; property bool erasing: false; property bool trial: false; property string updateSays; property string looked; property string updateVersion; property int updateDone; function readPicture() {} function readSystem() {} function regions() { return [] } }
    QtObject { id: network; property string kind: "cable"; property string name; property string address; property bool hasWifi: false; property bool wifiOn: false; function look() {} signal couldNotJoin(string name, string why, bool wrongPassword) }
    QtObject { id: bluetooth; property bool able: false; property var devices: []; function look(on) {} signal asks(string kind, string name, string code); signal couldNotConnect(string name, string why) }
    QtObject { id: family; property bool works: false; property bool canPin: false; property var children: [] }
    QtObject { id: systemPin; property bool can: true; property bool on: false; function look() {} }
    QtObject { id: oldSystem; property string name; property string state; property int percent; property real gets: 97e9; property string why; property bool encrypted; property bool readable: true; property bool copied; property string busy; property var did: []; function look() {} function copy(words) { did.push(["copy", words]) } function remove() { did.push(["remove"]) } signal came(string folder); signal couldNot(string what, string why, var detail) }
    QtObject { id: place; property bool rightToLeft: false; property string language; property string country; property string keyboard }
    QtObject { id: aloud; property bool on: false; property bool able: false }
    QtObject { id: sharper; property bool able: true; property bool on: false; property bool compares: false; property string did; property int looked: 0; function look() { looked++ } signal couldNot(); signal couldNotKeep() }
    QtObject { id: casting; property bool able: true; property bool on: false; property bool keeps: true; function choose(yes) { if (keeps) on = yes; return keeps } }
    QtObject { id: windows; property bool atHome: true }
    QtObject { id: tv; property bool able: false; function ask() {} }
    Inbox { id: mail }
    QtObject { id: bells; function written(minutes) { return String(minutes) } }
    SettingsPage { id: page; anchors.fill: parent; inbox: mail }
    SignalSpy { id: wantsApp; target: page; signalName: "wantsApp" }
    QtObject { id: apps; property var ids: []; property string started; function about(id) { return { name: id } } function has(id) { return ids.includes(id) } function start(id) { started = id } }
    SignalSpy { id: types; target: page; signalName: "type" }
    SignalSpy { id: asks; target: page; signalName: "ask" }
    SignalSpy { id: wants; target: page; signalName: "wantsPin" }
    SignalSpy { id: changes; target: page; signalName: "changesPin" }
    SignalSpy { id: tells; target: page; signalName: "tell" }
    SignalSpy { id: helps; target: page; signalName: "wantsHelp" }
    SignalSpy { id: ends; target: page; signalName: "endsPin" }

    TestCase {
        name: "Settings"
        when: windowShown
        function cleanup() { place.rightToLeft = false }
        function test_theSystemFromBefore() {
            const line = words => page.oldLines(false).find(one => one.label.startsWith(words))
            const last = spy => spy.signalArguments[spy.count - 1][0]
            compare(page.oldLines(false).length, 0)
            oldSystem.name = "Fedora"; oldSystem.did = []; asks.clear(); types.clear(); tells.clear()
            line("Bring over").run()
            compare(JSON.stringify(oldSystem.did), '[["copy",""]]')
            oldSystem.encrypted = true; oldSystem.did = []
            line("Bring over").run()
            last(types).done("old words")
            compare(JSON.stringify(oldSystem.did), '[["copy","old words"]]')
            // Nothing is removed without being asked, and whoever did not copy the files is told and can do that first.
            oldSystem.did = []
            line("Remove").run()
            compare(oldSystem.did.length, 0)
            verify(last(asks).text.startsWith("Its files were not brought over yet."))
            compare(last(asks).choices.map(choice => choice.label).join(), "Leave it as it is,Bring over its files first,Remove it")
            oldSystem.copied = true
            line("Remove").run()
            last(asks).choices[1].run()
            compare(JSON.stringify(oldSystem.did), '[["remove"]]')
            // Neither while our files do not fit, nor while the system is being changed, nor twice.
            oldSystem.did = []; asks.clear()
            oldSystem.why = "room"; line("Remove").run(); oldSystem.why = ""
            oldSystem.busy = "copy"; line("Remove").run(); line("Bring over").run(); oldSystem.busy = ""
            compare(asks.count, 0); compare(oldSystem.did.length, 0)
            verify(!page.oldLines(true).some(one => one.danger))
            oldSystem.couldNot("copy", "full", { needs: 50e9, free: 20e9 })
            compare(tells.signalArguments[0][1], "They need 50 GB, and there is room for 20 GB.")
            oldSystem.state = "moving"; oldSystem.percent = 30
            compare(page.oldLines(false).map(one => one.says).join(), "30%")
            oldSystem.state = oldSystem.name = ""
        }
        function test_whatTheTvSuggestsAndWhatIsMissing() {
            device.modes = [{ id: "1", name: "3840 × 2160, 60 Hz", best: false, used: true }, { id: "2", name: "2560 × 1440, 75 Hz", best: true, used: false }]
            const labels = page.pictureLines().map(line => line.label)
            device.modes = []
            const at = labels.indexOf("Suggested by the TV")
            verify(at > 0)
            // The hint stands with the resolutions, not at the end of the page.
            compare(labels.slice(at + 1, at + 4), ["3840 × 2160, 60 Hz", "More resolutions", "Is a resolution or rate missing?"])
        }
        function test_softerLoudSoundsAndTheMagnifier() {
            const sounds = () => page.soundLines().find(line => line.label === "Softer loud sounds")
            sounds().run()
            verify(night.on && sounds().value)
            night.able = false
            compare(sounds(), undefined)
            night.able = true; night.on = false
            const glass = () => page.pictureLines().find(line => line.label === "Magnifier")
            // It shows at once what it does, and is all gone when it is off.
            glass().run()
            verify(magnifier.offered); compare(magnifier.level, 1)
            magnifier.level = 3
            glass().run()
            verify(!magnifier.offered); compare(magnifier.level, 0)
            magnifier.able = false
            compare(glass(), undefined)
            magnifier.able = true
        }
        function test_messages() {
            const said = { title: "Not backed up", text: "Plug in the drive", icon: "", entry: "backup" }
            mail.take(Object.assign({ id: 1 }, said))
            mail.take(Object.assign({ id: 2 }, said, { title: "From a website", entry: "" }))
            compare(mail.unseen, 2)
            page.show("messages")
            compare(mail.unseen, 0)
            // Also what comes while they are on the screen.
            mail.take(Object.assign({ id: 3 }, said, { title: "Another" }))
            tryCompare(mail, "unseen", 0)
            // The page is still there while an app is in front of it.
            page.seen = false
            mail.take(Object.assign({ id: 4 }, said, { title: "During a film" }))
            wait(50)
            compare(mail.unseen, 1)
            page.seen = true
            compare(mail.unseen, 0)
            mail.withdraw(4)
            apps.ids = ["backup"]
            asks.clear()
            page.lines.find(line => line.label === "Not backed up").run()
            let choices = asks.signalArguments[0][0].choices
            choices[0].run()
            compare(wantsApp.signalArguments[0][0], "backup")
            choices[1].run()
            compare(mail.list.map(one => one.id), [3, 2])
            // Nobody knows what to open for this one.
            page.lines.find(line => line.label === "From a website").run()
            compare(asks.signalArguments[1][0].choices.length, 2)
            page.lines.find(line => line.label === "Take all away").run()
            compare(mail.list.length, 0)
            page.lines.find(line => line.label === "When something comes").run()
            asks.signalArguments[2][0].choices[2].run()
            compare(device.messages, "never")
            page.show("sound")
            apps.ids = []
        }
        function test_aPictureBehindTheHomeScreen() {
            const line = () => page.homeLines().find(one => one.label === "Picture behind the home screen")
            // Without Photos and without a picture there is nothing to do.
            apps.ids = []
            compare(line(), undefined)
            apps.ids = ["io.github.oncrumpet.photos"]
            asks.clear()
            line().run()
            compare(asks.signalArguments[0][0].choices.map(one => one.label), ["Open Photos"])
            asks.signalArguments[0][0].choices[0].run()
            compare(apps.started, "io.github.oncrumpet.photos")
            device.behind = "1"
            line().run()
            compare(asks.signalArguments[1][0].choices.map(one => one.label), ["Open Photos", "Take the picture away"])
            asks.signalArguments[1][0].choices[1].run()
            compare(device.behind, "")
        }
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
        // With a cable and with Wi-Fi, and never what the remote is on first where there is Wi-Fi.
        function test_phonesFindTheTv() {
            for (const wifi of [false, true]) {
                network.hasWifi = wifi
                casting.on = false
                page.show("network")
                if (wifi) keyClick(Qt.Key_Down)
                keyClick(Qt.Key_Return)
                verify(casting.on)
                verify(!network.wifiOn)
                keyClick(Qt.Key_Return)
                verify(!casting.on)
            }
            casting.keeps = false
            tells.clear()
            press("nearby")
            compare(tells.count, 1)
            tells.clear()
            casting.keeps = true
            casting.able = false
            verify(!page.lines.some(line => line.sign === "nearby"))
            casting.able = true
            network.hasWifi = false
        }
        function test_helpIsTheLastOfTheList() {
            page.show("")
            for (let i = 1; i < page.sections.length; i++) keyClick(Qt.Key_Down)
            compare(page.section, "help")
            keyClick(Qt.Key_Right)
            keyClick(Qt.Key_Return)
            compare(helps.count, 1)
        }
        function test_theTextSizeToo() {
            page.show("picture")
            const shown = page.lines[0].says
            keyClick(Qt.Key_Right)
            compare(device.size, 1)
            keyClick(Qt.Key_Return)
            compare(page.inside, "sizes")
            compare(page.lines.filter(line => line.value).map(line => line.label), [shown])
            keyClick(Qt.Key_Down)
            compare(device.size, 1)
            keyClick(Qt.Key_Return)
            compare(device.size, 1.1)
            compare(page.lines.filter(line => line.value).map(line => line.label), ["110%"])
            // The way back changes nothing.
            keyClick(Qt.Key_Left)
            compare(device.size, 1.1)
            compare(page.lines[0].says, "110%")
        }
        // The home screen's music has a volume of its own, which is there only while the music is on.
        function test_theMusicHasItsOwnVolume() {
            page.show("sound")
            for (const key of [Qt.Key_Down, Qt.Key_Down, Qt.Key_Down]) keyClick(key)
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
        function test_sharperVideo() {
            const films = () => page.lines.filter(line => line.sign === "film").length
            page.show("picture")
            // Coming back from a video, it asks how that went.
            for (const away of [true, false]) {
                windows.atHome = !away
                sharper.looked = 0
                if (away) { wait(0); compare(sharper.looked, 0) } else tryCompare(sharper, "looked", 1, 1000)
            }
            sharper.able = false
            compare(films(), 0)
            sharper.able = true
            compare(films(), 1)
            const off = page.lines.length
            press("film")
            verify(sharper.on)
            compare(page.lines.length, off + 1)
            page.lines.find(line => line.label === "Show before and after").run()
            verify(sharper.compares)
            // Each thing it can say has words, and what is not known says nothing.
            for (const did of ["fsrcnnx", "anime4k", "lanczos", "slow", "broken", "waiting"]) {
                sharper.did = did
                compare(page.lines.length, off + 2)
                verify(page.lines.some(line => line.kind === "says" && line.label === page.videoDid[did]))
            }
            sharper.did = ""
            press("film")
            verify(!sharper.on)
            compare(page.lines.length, off)
            sharper.couldNot()
            compare(tells.count, 1)
            sharper.couldNotKeep()
            compare(tells.count, 2)
        }
        function init() { sound.volume = 40; device.size = 1 }
    }
}
