// Something to read and one button, for a TV that shows no notifications. It takes its title and text
// from the command line. OK ends it well, Back ends it with 1: not read yet.
import QtQuick

Window {
    id: window
    readonly property var words: Qt.application.arguments.slice(-2)
    readonly property real u: Math.min(height, width * 9 / 16) / 1080
    title: "Crumpet OS"
    visibility: Window.FullScreen
    color: "#0b0d12"
    Column {
        anchors.centerIn: parent
        width: 1100 * window.u
        spacing: 36 * window.u
        Text { width: parent.width; text: window.words[0]; color: "#f3f4f8"; wrapMode: Text.Wrap; font { pixelSize: 60 * window.u; bold: true } }
        Text { width: parent.width; text: window.words[1]; color: "#aab2c3"; wrapMode: Text.Wrap; font.pixelSize: 34 * window.u }
        Rectangle {
            focus: true
            width: label.width + 96 * window.u; height: 92 * window.u; radius: height / 2
            color: "#f3f4f8"
            Accessible.role: Accessible.Button
            Accessible.name: label.text
            Text { id: label; anchors.centerIn: parent; text: "All right"; color: "#0e1014"; font { pixelSize: 34 * window.u; bold: true } }
            // A key that was held while it appeared is not an answer.
            Keys.onPressed: event => {
                if (event.isAutoRepeat) return
                if ([Qt.Key_Return, Qt.Key_Enter, Qt.Key_Select, Qt.Key_Space].includes(event.key)) Qt.exit(0)
                else if ([Qt.Key_Escape, Qt.Key_Back, Qt.Key_Backspace].includes(event.key)) Qt.exit(1)
            }
            TapHandler { onTapped: Qt.exit(0) }
        }
    }
}
