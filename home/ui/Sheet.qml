// A few choices in the middle of the screen, over a page that waits.
import QtQuick

FocusScope {
    id: sheet
    property string title
    property string text
    property string icon
    property var signs: []             // drawings that say the same, for who hardly reads
    property string topic              // what it is about, to take it back
    property var no: null              // when it is left without a choice
    property var choices: []
    property int patience: 0           // after so many milliseconds without a press it is left, if any
    property Item from: null
    readonly property var spokenTitle: [title, text]
    anchors.fill: parent
    visible: opacity > 0
    opacity: 0
    Behavior on opacity { NumberAnimation { duration: Look.quick } }
    readonly property real wide: 720 * Look.u
    readonly property bool shown: opacity === 1 || activeFocus

    // Also a press that leads nowhere shows that somebody is there.
    Keys.onPressed: event => { if (waiting.running) waiting.restart(); event.accepted = false }

    function ask(what) {
        title = what.title || ""
        text = what.text || ""
        icon = what.icon || ""
        signs = what.signs || []
        topic = what.topic || ""
        no = what.no || null
        patience = what.patience || 0
        // Whatever is chosen, the sheet goes first: the choice may open the next one.
        choices = what.choices.map(choice => Object.assign({}, choice, { run: () => { hide(); if (choice.run) choice.run() } }))
        lines.toFirst()
        opacity = 1
        if (patience) waiting.restart(); else waiting.stop()
        lines.forceActiveFocus()
    }
    function leave() { const then = no; hide(); if (then) then() }
    function hide() {
        no = null
        waiting.stop()
        if (!opacity) return
        opacity = 0
        lines.focus = false
        if (from) from.forceActiveFocus()
    }

    Timer { id: waiting; interval: sheet.patience; onTriggered: sheet.leave() }
    Rectangle { anchors.fill: parent; color: "#cc05070b" }
    TapHandler { onTapped: sheet.leave() }
    Rectangle {
        anchors.centerIn: parent
        width: sheet.wide
        height: inside.height + 80 * Look.u
        radius: 28 * Look.u
        color: Look.surface
        border { width: 1; color: Look.line }
        scale: sheet.opacity ? 1 : 0.96
        Behavior on scale { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }
        Column {
            id: inside
            anchors { top: parent.top; topMargin: 40 * Look.u; left: parent.left; right: parent.right; margins: 40 * Look.u }
            spacing: 24 * Look.u
            Row {
                id: drawn
                objectName: "drawn"
                visible: sheet.signs.length > 0
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 32 * Look.u
                Repeater {
                    model: sheet.signs
                    Sign {
                        required property string modelData
                        anchors.verticalCenter: parent.verticalCenter
                        name: modelData
                        size: (modelData === "go" ? 56 : 128) * Look.u
                        colour: modelData === "go" ? Look.dim : Look.text
                    }
                }
            }
            Row {
                id: head
                spacing: 24 * Look.u
                width: parent.width
                Image {
                    visible: sheet.icon !== ""
                    width: 72 * Look.u; height: width
                    sourceSize: Qt.size(Math.ceil(width), Math.ceil(width))
                    source: sheet.icon ? Look.icon(sheet.icon) : ""
                }
                Column {
                    width: parent.width - (sheet.icon ? 96 * Look.u : 0)
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8 * Look.u
                    Words { width: parent.width; text: sheet.title; wrapMode: Text.Wrap; font { pixelSize: 38 * Look.u; weight: Font.Bold } }
                    Words { width: parent.width; visible: text !== ""; text: sheet.text; color: Look.dim; wrapMode: Text.Wrap; font.pixelSize: 26 * Look.u }
                }
            }
            Item { // What the list puts below itself is no part of the column.
                width: parent.width
                height: lines.height
                Lines {
                    id: lines
                    width: parent.width
                    // With large letters the list is what gets shorter, so that the question stays on the screen.
                    height: Math.min(contentHeight, 620 * Look.u, Math.max(200 * Look.u, sheet.height - head.height - (drawn.visible ? drawn.height + drawn.parent.spacing : 0) - 152 * Look.u))
                    list: sheet.choices
                    round: contentHeight <= height + 1
                    onCurrentIndexChanged: if (waiting.running) waiting.restart()
                    onBack: sheet.leave()
                }
            }
        }
    }
}
