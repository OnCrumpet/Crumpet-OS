// What rings, with two buttons: end it, or five more minutes. The home screen shows it over every
// app, and Weather and clock where there is another home screen. "bells" is the Clock object. Ringing.qml
// also shows the last minute of the sleep timer with it.
import QtQuick

FocusScope {
    id: card
    property bool shows: false
    property int at: 0
    property string silent: ""         // why nothing is heard, if that is so
    property bool waits: false         // something else has the remote's keys
    signal over                        // somebody ended it here
    /// Somebody may be pressing OK for the film just when this comes.
    property bool ready: false
    readonly property var one: bells.ringing[0] || ({ kind: "timer", seconds: 60, minutes: 0 })
    /// Something else that asks in this place: { sign, what, buttons }.
    property var instead: null
    readonly property string sign: instead ? instead.sign : one.kind === "timer" ? "timer" : "bell"
    readonly property string what: instead ? instead.what : one.kind === "timer" ? qsTr("The time is up") : bells.written(one.minutes)
    readonly property string about: instead ? "" : one.kind === "timer" ? bell.lasts(one.seconds) : qsTr("Alarm")
    readonly property var spokenTitle: [what, about, silent]
    readonly property var spoken: [buttons[at].label]
    readonly property var buttons: instead ? instead.buttons : [{ label: qsTr("End it"), run: () => bells.stop() }, { label: qsTr("5 more minutes"), run: () => bells.later() }]
    visible: shows
    height: 200 * Look.u
    width: Math.max(760 * Look.u, inside.width + 80 * Look.u)
    function start() { at = 0; ready = false; soon.restart(); forceActiveFocus() }
    function press(which) { if (!ready) return; ready = false; buttons[which].run(); over() }
    Timer { id: soon; interval: 700; onTriggered: card.ready = true }
    Bell { id: bell }
    Press { id: key }
    Keys.onPressed: event => {
        event.accepted = true
        const by = event.key === Qt.Key_Left ? -1 : event.key === Qt.Key_Right ? 1 : 0
        if (by) at = Math.max(0, Math.min(1, at + (place.rightToLeft ? -by : by)))
        else if (event.isAutoRepeat) return
        else if (key.isOk(event.key)) press(at)
        else if (key.isBack(event.key)) press(0)
        // Up and down do nothing here, and the volume is not the app's.
    }
    Rectangle {
        anchors.fill: parent
        radius: 36 * Look.u
        color: Look.contrast ? Look.panel : "#fa151a26"
        border { width: 2 * Look.u; color: Look.accent }
    }
    Column {
        id: inside
        anchors.centerIn: parent
        spacing: 22 * Look.u
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 20 * Look.u
            Sign {
                anchors.verticalCenter: parent.verticalCenter
                name: card.sign
                size: 46 * Look.u
                colour: Look.accent
                transformOrigin: Item.Top
                SequentialAnimation on rotation {
                    running: card.shows && !card.instead && Look.quick > 0
                    loops: Animation.Infinite
                    NumberAnimation { to: 14; duration: 120 }
                    NumberAnimation { to: -14; duration: 240 }
                    NumberAnimation { to: 0; duration: 120 }
                    PauseAnimation { duration: 1400 }
                }
            }
            Words { anchors.verticalCenter: parent.verticalCenter; text: card.what; font { pixelSize: 42 * Look.u; weight: Font.Bold; features: { "tnum": 1 } } }
            Words { anchors.verticalCenter: parent.verticalCenter; text: card.about; color: Look.dim; font.pixelSize: 32 * Look.u }
            Sign { visible: card.silent !== ""; anchors.verticalCenter: parent.verticalCenter; name: "silent"; size: 40 * Look.u; colour: Look.bad }
            Words { visible: text !== ""; anchors.verticalCenter: parent.verticalCenter; text: card.silent; color: Look.bad; font.pixelSize: 28 * Look.u }
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 20 * Look.u
            Repeater {
                model: card.buttons
                Rectangle {
                    id: button
                    required property var modelData
                    required property int index
                    readonly property bool chosen: card.at === index && !card.waits
                    width: Math.max(300 * Look.u, label.implicitWidth + 60 * Look.u); height: 72 * Look.u; radius: height / 2
                    color: chosen ? Look.text : Look.contrast ? Look.panel : "#262d3b"
                    border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.label
                    TapHandler { onTapped: { card.at = button.index; card.press(button.index) } }
                    Words { id: label; anchors.centerIn: parent; text: button.modelData.label; color: button.chosen ? Look.onLight : Look.text; font { pixelSize: 30 * Look.u; weight: Font.DemiBold } }
                }
            }
        }
    }
}
