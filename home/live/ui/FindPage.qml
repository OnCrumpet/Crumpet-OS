// Finding channels, which everybody has to do once.
import QtQuick
import "../ui"

FocusScope {
    id: page
    signal leave
    signal done
    property bool failed: false
    property bool everywhere: false
    readonly property bool can: live.plugged || live.channels.length > 0
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true

    function start(all) { failed = false; everywhere = all; live.search(all) }
    Connections {
        target: live
        function onSearched(good) { if (good) page.done(); else page.failed = true }
        function onTroubleChanged() { if (live.searching && live.trouble) { live.stopSearch(); page.failed = true } }
    }
    readonly property string trouble: failed && live.trouble ? live.trouble : !can ? "tuner" : failed ? "nothing" : ""
    Press { id: press; onPressed: if (live.searching) live.stopSearch(); else if (page.can) page.start(page.trouble === "nothing" && !page.everywhere) }
    Keys.onPressed: event => {
        if (press.isBack(event.key)) {
            event.accepted = true
            if (event.isAutoRepeat) return
            if (live.searching) live.stopSearch(); else page.leave()
        } else press.keyDown(event)
    }

    Column {
        anchors.centerIn: parent
        width: 1100 * Look.u
        spacing: 28 * Look.u
        Sign { anchors.horizontalCenter: parent.horizontalCenter; name: "aerial"; size: 130 * Look.u; colour: live.searching ? Look.accent : Look.dim }
        Words {
            width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
            font { pixelSize: 46 * Look.u; weight: Font.DemiBold }
            Accessible.role: Accessible.AlertMessage; Accessible.name: text
            text: live.searching ? qsTr("Looking for channels…") : ({
                tuner: qsTr("Plug in a TV tuner"),
                busy: qsTr("Another program uses the TV tuner"),
                other: qsTr("This TV tuner is for another kind of television"),
                nothing: qsTr("No channels found")
            })[page.trouble] || qsTr("Your TV tuner is ready")
        }
        Words {
            width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
            color: Look.dim
            font.pixelSize: 28 * Look.u
            text: live.searching ? qsTr("This takes a few minutes. You only do it once.") : ({
                tuner: qsTr("With a USB TV tuner and an aerial you watch the free channels of your area here, without internet and without an account."),
                busy: qsTr("Close it, and try again."),
                other: qsTr("Television from an aerial works here in countries that use ATSC 1.0, DVB-T or DVB-T2. Satellite, cable and ATSC 3.0 do not yet."),
                nothing: qsTr("Is the aerial plugged into the tuner? A place near a window, or higher up, often helps. Then try again.")
            })[page.trouble] || qsTr("Connect the aerial to it, and let the TV find the free channels of your area.")
        }
        Item {
            visible: live.searching
            anchors.horizontalCenter: parent.horizontalCenter
            width: 800 * Look.u
            height: 70 * Look.u
            Rectangle {
                width: parent.width; height: 12 * Look.u; radius: height / 2; color: "#454c5c"
                Rectangle { anchors.left: parent.left; width: Math.max(parent.height, parent.width * live.progress); height: parent.height; radius: height / 2; color: Look.accent; Behavior on width { NumberAnimation { duration: Look.slow } } }
            }
            Words { anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom } text: qsTr("Found so far: %1").arg(live.found); font.features: { "tnum": 1 } }
        }
        Knob {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: live.searching || page.can
            chosen: visible && page.activeFocus
            sign: live.searching ? "close" : "aerial"
            text: live.searching ? qsTr("Stop") : page.trouble === "nothing" && !page.everywhere ? qsTr("Try again, on every frequency") : page.trouble ? qsTr("Try again") : qsTr("Find channels")
            onPressed: press.pressed()
        }
    }
}
