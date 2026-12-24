// Hours and minutes: up and down change the number, left and right go to the other one.
import QtQuick
import "../ui"

FocusScope {
    id: page
    property string title
    property bool lasts: false         // a length, and not a time of the day
    property int minutes: 0
    property bool goesOn: false        // the days are asked for next
    property int part: 0               // 0 hours, 1 minutes
    property var done: null
    property var no: null
    visible: false
    readonly property int hour: Math.floor(minutes / 60)
    readonly property string whole: lasts ? bell.lasts(minutes * 60) : bells.written(minutes)
    readonly property var spokenTitle: title
    readonly property var spoken: [whole]
    readonly property bool works: !lasts || minutes > 0
    function ask(what) {
        title = what.title; lasts = !!what.lasts; minutes = what.minutes; goesOn = !!what.goesOn; done = what.done; no = what.no
        part = lasts ? 1 : 0
        visible = true
        forceActiveFocus()
    }
    function turn(by) {
        if (part === 0) minutes = ((hour + by + 24) % 24) * 60 + minutes % 60
        else minutes = hour * 60 + (minutes % 60 + by + 60) % 60
    }
    Bell { id: bell }
    Press { id: press }
    Keys.onPressed: event => {
        event.accepted = true
        // Held, the minutes go by fives.
        const by = event.key === Qt.Key_Up ? 1 : event.key === Qt.Key_Down ? -1 : 0
        if (by) turn(event.isAutoRepeat && part === 1 ? by * 5 - (by > 0 ? minutes % 5 : -((5 - minutes % 5) % 5)) : by)
        else if (event.key === Qt.Key_Left) part = 0
        else if (event.key === Qt.Key_Right) part = 1
        else if (event.isAutoRepeat) return
        else if (press.isOk(event.key)) { if (!works) return; if (part === 0 && !lasts) { part = 1; return } visible = false; done(minutes) }
        else if (press.isBack(event.key)) { visible = false; no() }
        else event.accepted = false
    }
    Column {
        anchors.centerIn: parent
        spacing: 40 * Look.u
        Words { anchors.horizontalCenter: parent.horizontalCenter; width: Math.min(implicitWidth, page.width - 2 * Look.side); text: page.title; wrapMode: Text.Wrap; font { pixelSize: 54 * Look.u; weight: Font.Bold } }
        // A time is read from left to right in every language.
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true
            spacing: 34 * Look.u
            Repeater {
                model: 2
                Column {
                    id: wheel
                    required property int index
                    readonly property bool chosen: page.part === index && page.activeFocus
                    spacing: 16 * Look.u
                    Sign { anchors.horizontalCenter: parent.horizontalCenter; name: "up"; size: 48 * Look.u; opacity: wheel.chosen ? 1 : 0.15; TapHandler { onTapped: { page.part = wheel.index; page.turn(1) } } }
                    Rectangle {
                        width: 300 * Look.u; height: 240 * Look.u; radius: 32 * Look.u
                        color: wheel.chosen ? Look.text : Look.surface
                        border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                        TapHandler { onTapped: page.part = wheel.index }
                        Words { anchors.centerIn: parent; text: wheel.index ? bell.two(page.minutes % 60) : page.lasts ? bell.digits(page.hour) : bell.two(page.hour); color: wheel.chosen ? Look.onLight : Look.text; font { pixelSize: 150 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } } }
                    }
                    Sign { anchors.horizontalCenter: parent.horizontalCenter; name: "down"; size: 48 * Look.u; opacity: wheel.chosen ? 1 : 0.15; TapHandler { onTapped: { page.part = wheel.index; page.turn(-1) } } }
                }
            }
        }
        Words { anchors.horizontalCenter: parent.horizontalCenter; text: page.whole; color: page.works ? Look.accent : Look.dim; font { pixelSize: 44 * Look.u; weight: Font.DemiBold } }
        Words { anchors.horizontalCenter: parent.horizontalCenter; width: Math.min(implicitWidth, page.width - 2 * Look.side); horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: page.lasts ? qsTr("OK starts it.") : page.part ? page.goesOn ? qsTr("OK goes on to the days.") : "OK: " + qsTr("Save") : qsTr("OK goes on to the minutes."); color: Look.dim; font.pixelSize: 28 * Look.u }
    }
}
