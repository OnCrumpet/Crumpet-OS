// The four swipes, tried out once when somebody sees the home screen for the first time. Nothing on it shows that they are there,
// and without them no app can be left. What is done here counts for nothing else: the strip and the bar only tell it.
//
// It never comes in the way: it can be left at any moment, and is not there while the phone is locked or an app is open.
import QtCore
import QtQuick
import org.kde.layershell as LayerShell
import "../ui"

Window {
    id: lesson
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    property real above                // how high the bar is
    property int at: 0
    property bool again: false         // it was another movement than the one asked for
    readonly property bool done: at >= steps.length
    readonly property var step: done ? { title: qsTr("That is all"), text: qsTr("Swipe up in the middle of the home screen to see all apps. To practise again, open Settings, then Home screen.") } : steps[at]
    readonly property var steps: [
        { title: qsTr("Go home"), text: qsTr("Swipe up from the line at the bottom."), means: ["home"], not: qsTr("Put your finger on the line, and push it up quickly.") },
        { title: qsTr("See your open apps"), text: qsTr("Swipe up from the line. Hold still before you let go."), means: ["switcher"], not: qsTr("Swipe up to the middle, and wait a moment before you let go.") },
        { title: qsTr("Change to another app"), text: qsTr("Swipe along the line, to the side."), means: ["older", "newer"], not: qsTr("Stay on the line, and move your finger to the side.") },
        { title: qsTr("See what is new"), text: qsTr("Pull down from the very top."), means: ["shade"], not: qsTr("Begin at the time, and pull further down.") }
    ]
    readonly property bool wanted: !kept.learned || shown
    property bool shown: false         // asked for in the settings

    transientParent: null
    LayerShell.Window.scope: "crumpet-lesson"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    title: "Crumpet lesson"
    color: Look.ground
    visible: wanted && windows.atHome && !power.locked

    Settings {
        id: kept
        location: StandardPaths.writableLocation(StandardPaths.ConfigLocation) + "/crumpet-phone/lesson"
        property bool learned: false
    }
    function begin() { at = 0; again = false; shown = true }
    function learned() { kept.learned = true; kept.sync() }
    function leave() { learned(); shown = false; at = 0; again = false }
    /// What Touch calls the movement, or "shade". "stay" is a finger that only touched, or went back.
    function did(means) {
        if (done) { if (means === "home") leave(); return }
        again = !step.means.includes(means)
        if (!again) at += 1
        // Kept at once, in case nobody presses "Done". The last page still stays until then.
        if (done) { shown = true; learned() }
    }

    Backdrop { from: lesson.above; whole: lesson.screen.height }
    MouseArea { anchors.fill: parent }
    Item {
        id: inside
        readonly property bool wide: lesson.width > lesson.height
        anchors { fill: parent; margins: 24 * Look.u }

        // A small phone that shows the movement, over and over.
        Rectangle {
            id: phone
            height: Math.min(inside.wide ? parent.height : parent.height * 0.48, 340 * Look.u)
            width: height * 0.5
            x: inside.wide ? (parent.width / 2 - width) / 2 : (parent.width - width) / 2
            y: inside.wide ? (parent.height - height) / 2 : parent.height * 0.04
            radius: width * 0.12
            color: Look.panel
            border { width: 2 * Look.u; color: Look.contrast ? Look.text : "#40ffffff" }
            Rectangle { anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 7 * Look.u } width: parent.width * 0.36; height: 3 * Look.u; radius: height / 2; color: Look.text }
            Sign { visible: lesson.done; anchors.centerIn: parent; name: "check"; size: 64 * Look.u; colour: Look.accent }
            Rectangle {
                id: finger
                // From 0 to 1 on its way.
                property real way: device.calm ? 1 : 0
                readonly property var from: lesson.at === 3 ? [0.5, 0.05] : lesson.at === 2 ? [0.25, 0.94] : [0.5, 0.94]
                readonly property var to: lesson.at === 3 ? [0.5, 0.6] : lesson.at === 2 ? [0.75, 0.94] : lesson.at === 1 ? [0.5, 0.5] : [0.5, 0.35]
                visible: !lesson.done
                width: 30 * Look.u; height: width; radius: width / 2
                color: Look.accent
                x: phone.width * (from[0] + (to[0] - from[0]) * way) - width / 2
                y: phone.height * (from[1] + (to[1] - from[1]) * way) - height / 2
                // Its trail stays visible without any movement, for who asked for less of it.
                Rectangle {
                    z: -1
                    readonly property bool along: lesson.at === 2
                    readonly property real long: along ? (finger.to[0] - finger.from[0]) * phone.width * (finger.way) : Math.abs(finger.to[1] - finger.from[1]) * phone.height * finger.way
                    width: along ? long : 6 * Look.u; height: along ? 6 * Look.u : long; radius: 3 * Look.u
                    color: Look.accent; opacity: 0.45
                    x: along ? parent.width / 2 - long : (parent.width - width) / 2
                    y: along ? (parent.height - height) / 2 : finger.to[1] < finger.from[1] ? parent.height / 2 : parent.height / 2 - long
                }
            }
            SequentialAnimation {
                running: lesson.visible && !lesson.done && !device.calm
                loops: Animation.Infinite
                onRunningChanged: if (!running) { finger.way = 1; finger.opacity = 1 }
                PropertyAction { target: finger; property: "way"; value: 0 }
                NumberAnimation { target: finger; property: "opacity"; from: 0; to: 1; duration: 250 }
                NumberAnimation { target: finger; property: "way"; from: 0; to: 1; duration: 700; easing.type: Easing.InOutQuad }
                // It rests there where that is what matters.
                PauseAnimation { duration: lesson.at === 1 ? 1100 : 150 }
                NumberAnimation { target: finger; property: "opacity"; to: 0; duration: 250 }
                PauseAnimation { duration: 500 }
            }
        }
        Column {
            id: words
            width: inside.wide ? parent.width / 2 : parent.width
            x: inside.wide ? parent.width / 2 : 0
            y: inside.wide ? (parent.height - height - 60 * Look.u) / 2 : phone.y + phone.height + 24 * Look.u
            spacing: 10 * Look.u
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 7 * Look.u
                Repeater {
                    model: lesson.steps.length
                    Rectangle { required property int index; width: 8 * Look.u; height: width; radius: width / 2; color: index < lesson.at ? Look.accent : index === lesson.at ? Look.text : "#40ffffff" }
                }
            }
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: lesson.step.title; wrapMode: Text.Wrap; maximumLineCount: 2; font { pixelSize: 25 * Look.u; weight: Font.Bold } }
            Words {
                width: parent.width; horizontalAlignment: Text.AlignHCenter
                text: lesson.again ? lesson.step.not : lesson.step.text
                color: lesson.again ? Look.accent : Look.dim
                wrapMode: Text.Wrap; maximumLineCount: 5
                font.pixelSize: 17 * Look.u
                Accessible.role: Accessible.AlertMessage
                Accessible.name: lesson.step.title + ". " + text
            }
        }
        Rectangle {
            anchors { bottom: parent.bottom; horizontalCenter: words.horizontalCenter }
            width: Math.max(160 * Look.u, label.implicitWidth + 48 * Look.u); height: 50 * Look.u; radius: height / 2
            color: lesson.done ? Look.deepAccent : tap.pressed ? "#3b455a" : "#262d3b"
            Accessible.role: Accessible.Button
            Accessible.name: label.text
            Accessible.onPressAction: lesson.leave()
            Words { id: label; anchors.centerIn: parent; text: lesson.done ? qsTr("Done") : qsTr("Skip"); color: "white"; font { pixelSize: 16 * Look.u; weight: Font.DemiBold } }
            TapHandler { id: tap; onTapped: lesson.leave() }
        }
    }
}
