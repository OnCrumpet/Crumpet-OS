// A few choices in the middle of the screen, over a page that waits.
import QtQuick

FocusScope {
    id: sheet
    property string title
    property string text
    property string icon
    property var choices: []
    property Item from: null
    anchors.fill: parent
    visible: opacity > 0
    opacity: 0
    Behavior on opacity { NumberAnimation { duration: Look.quick } }
    readonly property bool shown: opacity === 1 || activeFocus

    function ask(what) {
        title = what.title || ""
        text = what.text || ""
        icon = what.icon || ""
        // Whatever is chosen, the sheet goes first: the choice may open the next one.
        choices = what.choices.map(choice => Object.assign({}, choice, { run: () => { hide(); if (choice.run) choice.run() } }))
        lines.toFirst()
        opacity = 1
        lines.forceActiveFocus()
    }
    function hide() {
        if (!opacity) return
        opacity = 0
        lines.focus = false
        if (from) from.forceActiveFocus()
    }

    Rectangle { anchors.fill: parent; color: "#cc05070b" }
    TapHandler { onTapped: sheet.hide() }
    Rectangle {
        anchors.centerIn: parent
        width: 720 * Look.u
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
                    Words { width: parent.width; visible: text !== ""; text: sheet.text; color: Look.dim; wrapMode: Text.Wrap; font.pixelSize: 24 * Look.u }
                }
            }
            Lines {
                id: lines
                width: parent.width
                height: Math.min(contentHeight, 620 * Look.u)
                list: sheet.choices
                onBack: sheet.hide()
            }
        }
    }
}
