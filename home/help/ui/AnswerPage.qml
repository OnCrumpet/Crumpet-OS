// One answer. Up and down move the text, left and right go along the buttons under it, which are
// always in sight.
import QtQuick
import "../ui"

FocusScope {
    id: page
    property var answer: null
    signal leave
    property bool deeper: false
    property string trouble: ""
    property int at: 0
    readonly property var steps: answer && answer.do || []
    readonly property bool leads: !!answer && help.grown && (help.pages.includes(answer.open || "") || help.apps.includes(answer.app || ""))
    readonly property var buttons: [
        ...(leads ? [{ label: answer.open ? qsTr("Show me the setting") : qsTr("Open the app"), run: () => { trouble = ""; help.open(answer.open || answer.app) } }] : []),
        ...(answer && answer.deeper && help.grown ? [{ label: deeper ? qsTr("Less detail") : qsTr("More detail"), run: () => deeper = !deeper }] : []),
        { label: qsTr("Back to the questions"), run: () => leave() }
    ]
    // The whole answer when one comes to it, and then only the button.
    readonly property var spoken: [buttons[Math.min(at, buttons.length - 1)].label]
    readonly property var spokenTitle: !answer ? [] : [answer.ask, answer.say || "", ...steps, answer.then || "",
        ...(answer.shows === "device" ? help.device.map(one => one.name + ": " + one.value) : []), ...(deeper ? answer.deeper : []), trouble]

    function arrive() { deeper = false; trouble = ""; at = 0; text.contentY = 0; forceActiveFocus() }
    onButtonsChanged: at = Math.min(at, buttons.length - 1)

    Press { id: press }
    Keys.onPressed: event => {
        const right = event.key === Qt.Key_Right
        if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) text.move(event.key === Qt.Key_Down ? 1 : -1)
        else if (right || event.key === Qt.Key_Left) at = Math.max(0, Math.min(buttons.length - 1, at + (right !== device.rightToLeft ? 1 : -1)))
        else if (press.isOk(event.key)) { if (!event.isAutoRepeat) buttons[at].run() }
        else if (press.isBack(event.key)) { if (!event.isAutoRepeat) leave() }
        else return
        event.accepted = true
    }

    Flickable {
        id: text
        anchors { top: parent.top; bottom: foot.top; horizontalCenter: parent.horizontalCenter }
        // Long lines are hard to read.
        width: Math.min(parent.width - 2 * Look.side, 1500 * Look.u)
        contentHeight: all.height
        clip: true
        readonly property real end: Math.max(0, contentHeight - height)
        onEndChanged: contentY = Math.min(contentY, end)
        Behavior on contentY { enabled: !text.moving; NumberAnimation { duration: Look.smooth; easing.type: Easing.OutCubic } }
        function move(by) { contentY = Math.max(0, Math.min(end, contentY + by * height * 0.5)) }
        function toDetail() { contentY = Math.min(end, Math.max(0, detail.y - 40 * Look.u)) }
        Column {
            id: all
            width: text.width
            // Only now is the detail in its place.
            onHeightChanged: if (page.deeper) text.toDetail()
            topPadding: 76 * Look.u
            bottomPadding: 50 * Look.u
            spacing: 30 * Look.u
            component Said: Words {
                width: all.width
                wrapMode: Text.Wrap
                elide: Text.ElideNone
                lineHeight: 1.2
                font.pixelSize: 32 * Look.u
                visible: text !== ""
            }
            Said { text: page.answer ? page.answer.ask : ""; lineHeight: 1.05; bottomPadding: 10 * Look.u; font { pixelSize: 54 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
            Said { text: page.answer && page.answer.say || "" }
            Repeater {
                model: page.steps
                Item {
                    id: step
                    required property string modelData
                    required property int index
                    width: all.width
                    height: Math.max(number.height, does.height)
                    Rectangle {
                        id: number
                        anchors.left: parent.left
                        width: 54 * Look.u; height: width; radius: width / 2
                        color: Look.contrast ? Look.ground : Look.deepAccent
                        border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                        Words { anchors.centerIn: parent; text: Number(step.index + 1).toLocaleString(Qt.locale(), "f", 0); color: "white"; font { pixelSize: 30 * Look.u; weight: Font.Bold } }
                    }
                    Said {
                        id: does
                        anchors { left: number.right; leftMargin: 28 * Look.u }
                        width: parent.width - number.width - 28 * Look.u
                        topPadding: 6 * Look.u
                        text: step.modelData
                    }
                }
            }
            Said { text: page.answer && page.answer.then || ""; color: Look.dim }
            Rectangle {
                visible: !!page.answer && page.answer.shows === "device"
                width: parent.width
                height: facts.height + 56 * Look.u
                radius: Look.corner
                color: Look.surface
                border { width: 1; color: Look.line }
                Column {
                    id: facts
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 36 * Look.u }
                    spacing: 10 * Look.u
                    Repeater {
                        model: help.device
                        Words { required property var modelData; width: facts.width; wrapMode: Text.Wrap; text: modelData.name + ": " + modelData.value; font.pixelSize: 30 * Look.u }
                    }
                }
            }
            Column {
                id: detail
                visible: page.deeper
                width: parent.width
                spacing: 20 * Look.u
                Rectangle { width: parent.width; height: Math.max(1, 2 * Look.u); color: Look.line }
                Repeater {
                    model: page.deeper && page.answer ? page.answer.deeper : []
                    Said { required property string modelData; text: modelData; color: Look.dim; font.pixelSize: 28 * Look.u }
                }
            }
        }
    }
    // There is more below.
    Sign {
        anchors { horizontalCenter: parent.horizontalCenter; top: foot.top; topMargin: 4 * Look.u }
        name: "down"; size: 40 * Look.u; colour: Look.accent
        visible: text.contentY < text.end - 4
    }

    Column {
        id: foot
        anchors { bottom: parent.bottom; bottomMargin: 56 * Look.u; horizontalCenter: parent.horizontalCenter }
        width: text.width
        topPadding: 48 * Look.u
        spacing: 16 * Look.u
        Words { width: parent.width; visible: text !== ""; text: page.trouble; color: Look.bad; wrapMode: Text.Wrap; font.pixelSize: 28 * Look.u }
        // On more than one line where the words are long or large.
        Flow {
            width: parent.width
            spacing: 18 * Look.u
            Repeater {
                model: page.buttons
                Rectangle {
                    id: button
                    required property var modelData
                    required property int index
                    readonly property bool chosen: page.at === index && page.activeFocus
                    width: Math.min(label.implicitWidth + 64 * Look.u, foot.width)
                    height: 76 * Look.u
                    radius: height / 2
                    color: chosen ? Look.text : Look.contrast ? Look.ground : "#24ffffff"
                    border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                    Behavior on color { ColorAnimation { duration: Look.quick } }
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.label
                    Accessible.focused: chosen
                    Words { id: label; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 40 * Look.u); text: button.modelData.label; color: button.chosen ? Look.onLight : Look.text; font { pixelSize: 28 * Look.u; weight: Font.DemiBold } }
                    TapHandler { onTapped: { page.at = button.index; button.modelData.run() } }
                }
            }
        }
    }
}
