// A few choices, from the bottom of the screen.
import QtQuick
import "../ui"

Item {
    id: sheet
    property string title
    property string text
    property string icon
    property var choices: []
    property bool shown: false
    // Something to type first, a password for one: { secret, digits, least, label, does }
    property var field: null
    // What happens when it is closed without a choice, and what the question is about.
    property var no: null
    property string topic
    visible: under.opacity > 0
    z: 10

    function ask(what) {
        if (shown) leave()   // Whoever asked before gets a no.
        title = what.title || ""; text = what.text || ""; icon = what.icon || ""
        field = what.field || null
        no = what.no || null; topic = what.topic || ""
        typed.text = ""
        choices = what.choices || []
        shown = true
        if (field) typed.forceActiveFocus()
    }
    function hide() { shown = false; if (typed.focus) { typed.focus = false; Qt.inputMethod.hide() } typed.text = "" }
    function leave() { const then = no; hide(); if (then) then() }
    /// The question answered itself. Says whether it was still there.
    function takeBack(about) { const there = shown && topic === about; if (there) hide(); return there }
    function done() { if (typed.text.length < (field.least || 1)) return; const does = field.does, word = typed.text; hide(); does(word) }

    Rectangle {
        id: under
        anchors.fill: parent
        color: "#a605070b"
        opacity: sheet.shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
        MouseArea { anchors.fill: parent; onClicked: sheet.leave() }
    }
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width - 20 * Look.u, 460 * Look.u)
        height: inside.height + 40 * Look.u
        y: sheet.shown ? parent.height - height - 10 * Look.u : parent.height
        Behavior on y { NumberAnimation { duration: Look.smooth; easing.type: Easing.OutCubic } }
        radius: 28 * Look.u
        color: Look.surface
        border { width: 1; color: Look.line }
        MouseArea { anchors.fill: parent }
        Column {
            id: inside
            anchors { top: parent.top; left: parent.left; right: parent.right; margins: 20 * Look.u }
            spacing: 14 * Look.u
            Row {
                width: parent.width
                spacing: 14 * Look.u
                Image { visible: sheet.icon !== ""; width: 44 * Look.u; height: width; sourceSize: Qt.size(132, 132); source: sheet.icon ? Look.icon(sheet.icon) : "" }
                Column {
                    width: parent.width - (sheet.icon ? 58 * Look.u : 0)
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 3 * Look.u
                    Words { width: parent.width; text: sheet.title; wrapMode: Text.Wrap; maximumLineCount: 3; font { pixelSize: 19 * Look.u; weight: Font.Bold } }
                    Words { width: parent.width; visible: text !== ""; text: sheet.text; color: Look.dim; wrapMode: Text.Wrap; maximumLineCount: 6; font.pixelSize: 14 * Look.u }
                }
            }
            Rectangle {
                visible: sheet.field !== null
                width: parent.width; height: 52 * Look.u; radius: 14 * Look.u
                color: Look.ground
                border { width: 2; color: Look.accent }
                TextInput {
                    id: typed
                    property bool seen: false
                    anchors { left: parent.left; right: eye.left; top: parent.top; bottom: parent.bottom; leftMargin: 14 * Look.u; rightMargin: 14 * Look.u }
                    verticalAlignment: TextInput.AlignVCenter
                    clip: true
                    color: Look.text
                    font { family: Look.font; pixelSize: 17 * Look.u }
                    echoMode: sheet.field && sheet.field.secret && !seen ? TextInput.Password : TextInput.Normal
                    inputMethodHints: sheet.field && sheet.field.secret ? Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText : sheet.field && sheet.field.digits ? Qt.ImhDigitsOnly : Qt.ImhNone
                    onAccepted: sheet.done()
                }
                Sign {
                    id: eye
                    visible: !!sheet.field && !!sheet.field.secret
                    anchors { right: parent.right; rightMargin: 14 * Look.u; verticalCenter: parent.verticalCenter }
                    name: "eye"; size: 22 * Look.u; colour: typed.seen ? Look.accent : Look.dim
                    TapHandler { margin: 12 * Look.u; onTapped: typed.seen = !typed.seen }
                }
            }
            Rectangle {
                visible: sheet.field !== null
                readonly property bool enough: typed.text.length >= (sheet.field ? sheet.field.least || 1 : 1)
                width: parent.width; height: 50 * Look.u; radius: 14 * Look.u
                color: enough ? Look.deepAccent : "#262d3b"
                // It says why it does nothing yet.
                Words { anchors.centerIn: parent; text: parent.enough || sheet.field && (sheet.field.least || 1) < 2 ? (sheet.field ? sheet.field.label : "") : qsTr("At least %1 letters").arg(sheet.field ? sheet.field.least || 1 : 1); color: parent.enough ? "white" : Look.dim; font { pixelSize: 16 * Look.u; weight: Font.DemiBold } }
                TapHandler { onTapped: sheet.done() }
            }
            Choices {
                width: parent.width
                height: Math.min(contentHeight, sheet.height * 0.55)
                // Whatever is chosen, the sheet goes first: the choice may open the next one.
                list: sheet.choices.map(c => Object.assign({}, c, { run: () => { sheet.hide(); if (c.run) c.run() } }))
            }
        }
    }
}
