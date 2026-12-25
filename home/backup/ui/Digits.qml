// Twenty digits, with the arrows and OK, the number keys of a remote or a keyboard, or a finger.
import QtQuick
import "../ui"

FocusScope {
    id: pad
    property string typed
    property bool checking: false
    readonly property int most: 20
    signal entered(string code)
    signal back
    property int at: 4                 // the key the remote is on: first the 5, in the middle
    readonly property var keys: ["1", "2", "3", "4", "5", "6", "7", "8", "9", "delete", "0", "check"]
    readonly property bool full: typed.length === most
    function start() { typed = ""; at = 4; checking = false }
    function hit(key) {
        if (checking) return
        if (key === "delete") typed = typed.slice(0, -1)
        else if (key === "check") { if (full) { checking = true; entered(typed) } }
        else if (!full) { typed += key; if (full) at = 11 }
    }
    Press { id: press }
    Keys.onPressed: event => {
        event.accepted = true
        const column = at % 3
        if (event.key === Qt.Key_Left) { if (column > 0) at-- }
        else if (event.key === Qt.Key_Right) { if (column < 2) at++ }
        else if (event.key === Qt.Key_Up) { if (at > 2) at -= 3 }
        else if (event.key === Qt.Key_Down) { if (at < 9) at += 3 }
        else if (event.isAutoRepeat && event.key !== Qt.Key_Backspace) return
        else if (event.key >= Qt.Key_0 && event.key <= Qt.Key_9) hit(String(event.key - Qt.Key_0))
        else if (event.key === Qt.Key_Backspace && typed) hit("delete")
        else if (press.isOk(event.key)) hit(keys[at])
        else if (press.isBack(event.key)) back()
    }
    // The keys are the same way round in every language.
    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: true
    Column {
        anchors.centerIn: parent
        spacing: 40 * Look.u
        scale: Math.min(1, pad.height / height, pad.width / width)
        Code { anchors.horizontalCenter: parent.horizontalCenter; digits: pad.typed; empty: true }
        Grid {
            columns: 3
            spacing: 18 * Look.u
            anchors.horizontalCenter: parent.horizontalCenter
            Repeater {
                model: pad.keys
                Rectangle {
                    id: key
                    required property string modelData
                    required property int index
                    readonly property bool digit: modelData.length === 1
                    readonly property bool chosen: pad.at === index && pad.activeFocus
                    readonly property bool works: !pad.checking && (modelData !== "check" || pad.full)
                    width: 150 * Look.u; height: 112 * Look.u; radius: 24 * Look.u
                    color: chosen ? Look.text : modelData === "check" && works ? Look.deepAccent : Look.surface
                    border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                    Accessible.role: Accessible.Button
                    Accessible.name: digit ? modelData : modelData === "check" ? qsTr("OK") : qsTr("Delete")
                    Accessible.focused: chosen
                    TapHandler { onTapped: { pad.forceActiveFocus(); pad.at = key.index; pad.hit(key.modelData) } }
                    Words { visible: key.digit; anchors.centerIn: parent; text: key.modelData; color: key.chosen ? Look.onLight : Look.text; font { pixelSize: 46 * Look.u; weight: Font.Medium } }
                    Sign { visible: !key.digit; anchors.centerIn: parent; name: key.digit ? "check" : key.modelData; size: 42 * Look.u; opacity: key.works ? 1 : 0.4; colour: key.chosen ? Look.onLight : Look.text }
                }
            }
        }
    }
}
