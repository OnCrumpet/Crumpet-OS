// The last minute of the sleep timer, in the place where an alarm rings.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    QtObject { id: windows; property bool works: false; property bool atHome: true }
    QtObject { id: place; property bool rightToLeft: false }
    QtObject { id: sound; property bool works: true; property bool muted: false; property int volume: 40 }
    QtObject { id: keys; property bool resting: false; property var holder: null; function take(who) { holder = who } }
    QtObject { id: bells; property var ringing: []; property int ended: 0; signal changed(); function shown() {} function written(minutes) { return "7:00" } function stop() { ended++; ringing = []; changed() } function later() {} }
    QtObject { id: bedtime; property bool soon: false; property bool waits: false; property int chosen: 15; signal changed(); function set(minutes) { chosen = minutes; soon = false; changed() } }
    Ringing { id: shown }

    TestCase {
        name: "Ringing"
        when: windowShown
        readonly property var card: shown.contentItem.children[0]
        function begin(soon) { bedtime.soon = soon; bedtime.changed() }
        function cleanup() { bells.ringing = []; keys.resting = false; bedtime.chosen = 15; begin(false); bells.changed() }
        function test_lastMinute() {
            verify(!shown.open)
            begin(true)
            verify(shown.open)
            compare(keys.holder, shown)
            compare(card.what, "The TV turns off in a minute")
            compare(card.buttons.map(one => one.label), ["30 more minutes", "Leave it on"])
            tryVerify(() => card.ready)
            card.press(0)
            compare(bedtime.chosen, 30)
            verify(!shown.open)
            tryCompare(keys, "holder", null)
            begin(true)
            tryVerify(() => card.ready)
            card.press(1)
            compare(bedtime.chosen, 0)
        }
        // OK that was meant for the film answers nothing.
        function test_notAtOnce() {
            begin(true)
            card.press(1)
            compare(bedtime.chosen, 15)
        }
        function test_aDarkScreenStaysDark() {
            keys.resting = true
            begin(true)
            verify(!shown.open)
            // Somebody comes back in that minute.
            keys.resting = false
            verify(shown.open)
        }
        // The alarm goes first: the timer waits for it, and its buttons are the alarm's.
        function test_anAlarmMeanwhile() {
            begin(true)
            tryVerify(() => card.ready)
            bells.ringing = [{ kind: "alarm", minutes: 420 }]
            bells.changed()
            verify(bedtime.waits)
            compare(card.what, "7:00")
            verify(!card.ready)
            compare(card.buttons.map(one => one.label), ["End it", "5 more minutes"])
            tryVerify(() => card.ready)
            bedtime.soon = false
            card.press(0)
            compare(bells.ended, 1)
            compare(bedtime.chosen, 15)
            verify(!shown.open && !bedtime.waits)
        }
    }
}
