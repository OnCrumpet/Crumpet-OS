// Typing with a remote. A real keyboard works too, at any time.
import QtQuick

FocusScope {
    id: board
    property string title
    property string text
    property bool secret: false
    property bool seen: false
    property int least: 0
    property var done: null
    property var no: null
    property string topic
    property string finishes: qsTr("Join")
    property Item from: null
    property bool upper: false
    property bool capital: false
    property bool marks: false
    property int row: 0
    property int column: 0
    anchors.fill: parent
    visible: false

    readonly property var letters: ["1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm._@"]
    readonly property var signs: ["1234567890", "!\"#$%&'()*", "+,/:;<=>?[", "\\]^`{|}~€£"]
    readonly property var keys: [
        ...(marks ? signs : letters).map(line => [...line].map(c => ({ types: upper && !marks ? c.toUpperCase() : c, wide: 1 }))),
        [{ does: "shift", sign: "shift", wide: 1.5, on: upper }, { does: "marks", label: marks ? "abc" : "#+=", wide: 1.5 },
         { types: " ", label: qsTr("space"), wide: 4 }, { does: "delete", sign: "delete", wide: 1.5 }, { does: "done", label: finishes, wide: 1.5 }]
    ]
    /// Each key when one comes to it, and what was typed, but of a password only how much.
    readonly property var spoken: {
        const key = keys[row][column]
        return !key ? [] : [key.does === "shift" ? qsTr("Capital letters") : key.does === "marks" ? marks ? qsTr("Letters") : qsTr("Signs") : key.does === "delete" ? qsTr("Delete") : key.label || key.types, key.does === "shift" ? key.on ? qsTr("Switched on") : qsTr("Switched off") : ""]
    }
    readonly property var spokenTitle: title
    /// Also while a password can be seen: who is near may not see the screen, but would hear it.
    readonly property var spokenState: !text ? "" : secret ? qsTr("%1 typed").arg(text.length) : text
    function ask(what) {
        title = what.title; secret = !!what.secret; least = what.least || 0; done = what.done
        no = what.no || null; topic = what.topic || ""; finishes = what.finish || qsTr("Join")
        text = ""; seen = false; upper = capital = !!what.capital; marks = false; row = what.digits ? 0 : 1; column = 0
        visible = true
        forceActiveFocus()
    }
    /// The first letter of a name is a capital, also after a wrong one was taken away.
    function rub() { text = text.slice(0, -1); if (!text && capital) upper = true }
    function hide() { visible = false; text = ""; if (from) from.forceActiveFocus() }
    function leave() { const then = no; hide(); if (then) then() }
    function middle(r, c) {
        let x = 0
        for (let i = 0; i < c; i++) x += keys[r][i].wide
        return x + keys[r][c].wide / 2
    }
    function vertical(by) {
        const next = row + by
        if (next < 0 || next >= keys.length) return
        const x = middle(row, column)
        let best = 0
        for (let i = 1; i < keys[next].length; i++)
            if (Math.abs(middle(next, i) - x) < Math.abs(middle(next, best) - x)) best = i
        row = next; column = best
    }
    function finish() {
        if (text.length < least) return
        const typed = text, then = done
        hide()
        then(typed)
    }
    function hit(key) {
        if (key.types) { text += key.types; if (upper) upper = false }
        else if (key.does === "shift") upper = !upper
        else if (key.does === "marks") marks = !marks
        else if (key.does === "delete") rub()
        else finish()
    }
    Keys.onPressed: event => {
        event.accepted = true
        const last = keys[row].length - 1
        if (event.key === Qt.Key_Left) column = column ? column - 1 : last
        else if (event.key === Qt.Key_Right) column = column < last ? column + 1 : 0
        else if (event.key === Qt.Key_Up) vertical(-1)
        else if (event.key === Qt.Key_Down) vertical(1)
        else if (event.key === Qt.Key_Menu) seen = !seen
        else if (event.key === Qt.Key_Backspace) rub()
        else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) leave()
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Select) { if (!event.isAutoRepeat) hit(keys[row][column]) }
        else if (event.text && event.text >= " ") text += event.text
    }

    Rectangle { anchors.fill: parent; color: "#e605070b" }
    Column {
        anchors.centerIn: parent
        // At the largest size it would be higher than the screen.
        scale: Math.min(1, 0.94 * board.height / height, 0.94 * board.width / width)
        spacing: 30 * Look.u
        Words { width: grid.width; wrapMode: Text.Wrap; text: board.title; font { pixelSize: 40 * Look.u; weight: Font.Bold } }
        Rectangle {
            width: grid.width; height: 84 * Look.u; radius: 16 * Look.u
            color: Look.surface
            border { width: 2 * Look.u; color: Look.accent }
            Words {
                anchors { verticalCenter: parent.verticalCenter; left: parent.left; right: parent.right; margins: 28 * Look.u }
                text: (board.secret && !board.seen ? "•".repeat(board.text.length) : board.text) + "▏"
                font.pixelSize: 34 * Look.u
                elide: Text.ElideLeft
            }
        }
        Column {
            id: grid
            // The keys are the same in every language.
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true
            spacing: 12 * Look.u
            Repeater {
                model: board.keys
                Row {
                    id: line
                    required property var modelData
                    required property int index
                    spacing: 12 * Look.u
                    Repeater {
                        model: line.modelData
                        Rectangle {
                            id: key
                            required property var modelData
                            required property int index
                            readonly property bool chosen: board.row === line.index && board.column === index
                            readonly property bool off: modelData.does === "done" && board.text.length < board.least
                            width: (modelData.wide * 104 - 12) * Look.u
                            height: 80 * Look.u
                            radius: 14 * Look.u
                            color: chosen ? Look.text : modelData.on ? Look.deepAccent : modelData.does === "done" && !off ? Look.deepAccent : "#262d3b"
                            opacity: off && !chosen ? 0.5 : 1
                            TapHandler { onTapped: { board.row = line.index; board.column = key.index; board.hit(key.modelData) } }
                            Words {
                                visible: !key.modelData.sign
                                anchors.centerIn: parent
                                text: key.modelData.label || key.modelData.types || ""
                                color: key.chosen ? (key.off ? "#7a8090" : Look.onLight) : Look.text
                                font { pixelSize: (key.modelData.label ? 26 : 32) * Look.u; weight: Font.Medium }
                            }
                            Sign { visible: !!key.modelData.sign; name: key.modelData.sign || ""; anchors.centerIn: parent; colour: key.chosen ? Look.onLight : Look.text }
                        }
                    }
                }
            }
        }
        Words {
            visible: board.secret
            color: Look.dim
            font.pixelSize: 25 * Look.u
            text: board.least > 1 && board.text.length < board.least ? qsTr("At least %1 characters. The Menu key shows what is typed.").arg(board.least) : qsTr("The Menu key shows what is typed.")
        }
    }
}
