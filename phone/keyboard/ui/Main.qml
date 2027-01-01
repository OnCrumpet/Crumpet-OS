// The keyboard. Its window is a little higher than the keys, for what pops up above them. All
// touches go to the program, which says what is pressed.
import QtQuick

Window {
    id: window
    color: "transparent"
    visible: false
    title: "Crumpet keyboard"

    Rectangle {
        anchors { fill: parent; topMargin: keyboard.head }
        color: Look.ground
    }
    Repeater {
        model: keyboard.keys
        Cap {}
    }
    // Which page of the emoji this is.
    Row {
        visible: keyboard.leaves > 1
        anchors.horizontalCenter: parent.horizontalCenter
        y: keyboard.head
        spacing: 3
        Repeater {
            model: keyboard.leaves
            Rectangle {
                required property int index
                width: Math.min(14, 200 / keyboard.leaves); height: 2; radius: 1
                color: index === keyboard.leaf ? Look.accent : Look.special
            }
        }
    }

    Rectangle {
        readonly property var key: keyboard.bubble >= 0 ? keyboard.keys[keyboard.bubble] : null
        visible: key !== null
        width: Math.max(46, letter.implicitWidth + 20); height: 52
        x: key ? Math.max(3, Math.min(window.width - width - 3, key.x + key.wide / 2 - width / 2)) : 0
        y: key ? key.y - height : 0
        radius: 12
        color: Look.pressed
        border { width: 1; color: "#22ffffff" }
        Text {
            id: letter
            anchors.centerIn: parent
            text: parent.key ? (keyboard.upper ? parent.key.upper : parent.key.lower) : ""
            color: Look.text
            font { family: Look.font; pixelSize: 28 }
        }
    }

    Rectangle {
        visible: keyboard.choices.length > 0
        x: keyboard.choicesPlace.x - 3; y: keyboard.choicesPlace.y - 54
        width: keyboard.choicesPlace.width + 6; height: 50
        radius: 12
        color: Look.pressed
        border { width: 1; color: "#22ffffff" }
        Row {
            anchors { fill: parent; margins: 3 }
            Repeater {
                model: keyboard.choices
                Rectangle {
                    required property string modelData
                    required property int index
                    readonly property bool chosen: index === keyboard.chosen
                    width: keyboard.choicesPlace.width / keyboard.choices.length; height: 44
                    radius: 10
                    color: chosen ? Look.accent : "transparent"
                    Text {
                        anchors.centerIn: parent
                        text: parent.modelData
                        color: parent.chosen ? Look.ink : Look.text
                        font { family: Look.font; pixelSize: keyboard.emoji ? 26 : parent.modelData.length > 2 ? 15 : 22 }
                    }
                }
            }
        }
    }
}
