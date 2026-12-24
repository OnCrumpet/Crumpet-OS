// A list that arrow keys move through. Each choice is { text, note, mark, act }: "note" is smaller and
// at the end of the line, "mark" says that it is the one in use, and "act" is what OK does.
import QtQuick

ListView {
    id: list
    property var choices: []
    property real u: 1
    property bool waits: false
    property var keepBy: c => c.text
    readonly property var chosen: choices[currentIndex]

    // Networks come and go while someone is choosing. What was highlighted stays so.
    onChoicesChanged: {
        const was = model?.[currentIndex]
        model = choices
        const at = was ? choices.findIndex(c => keepBy(c) === keepBy(was)) : -1
        currentIndex = at >= 0 ? at : Math.max(0, choices.findIndex(c => c.first))
    }

    focus: true
    clip: true
    spacing: 10 * u
    keyNavigationEnabled: true
    highlightMoveDuration: 120
    preferredHighlightBegin: height * .2
    preferredHighlightEnd: height * .8
    highlightRangeMode: ListView.ApplyRange
    opacity: waits ? .5 : 1
    Keys.onPressed: event => {
        if (waits) { event.accepted = true; return }
        if (![Qt.Key_Return, Qt.Key_Enter, Qt.Key_Select, Qt.Key_Space].includes(event.key)) return
        event.accepted = true
        // A held button, or the press that opened this page, must not choose here.
        if (!event.isAutoRepeat) chosen?.act?.()
    }

    delegate: Rectangle {
        id: line
        required property var modelData
        required property int index
        readonly property bool current: ListView.isCurrentItem && list.activeFocus
        width: list.width
        height: 88 * list.u
        radius: 18 * list.u
        color: current ? "#f0a070" : "#1a1f2b"

        Text {
            id: words
            anchors { left: parent.left; leftMargin: 32 * list.u; right: aside.left; rightMargin: 20 * list.u; verticalCenter: parent.verticalCenter }
            text: (line.modelData.mark ? "✓  " : "") + line.modelData.text
            textFormat: Text.PlainText
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignLeft
            color: line.current ? "#0e1014" : "#f3f4f8"
            font.pixelSize: 36 * list.u
        }
        Text {
            id: aside
            anchors { right: parent.right; rightMargin: 32 * list.u; verticalCenter: parent.verticalCenter }
            text: line.modelData.note ?? ""
            textFormat: Text.PlainText
            color: line.current ? "#0e1014" : "#aab2c3"
            font.pixelSize: 30 * list.u
        }
        Accessible.role: Accessible.Button
        Accessible.name: words.text
        TapHandler { onTapped: { list.currentIndex = line.index; line.modelData.act?.() } }
    }
}
