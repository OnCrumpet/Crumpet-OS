// Asks for digits, over whatever is open. It needs no keyboard, so the app under it keeps its own.
import QtQuick
import org.kde.layershell as LayerShell
import "../ui"

Window {
    id: pad
    property real above                // the bar
    property string heading
    property string text
    property string trouble
    property string typed
    property bool checking: false
    /// Nobody waits for the PIN any more.
    property bool late: false
    property int least: 4
    property var does: null
    property var leaves: null
    transientParent: null
    LayerShell.Window.scope: "crumpet-pin"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    // The bar stays in sight, so that nobody takes this for the lock screen.
    LayerShell.Window.margins.top: above
    LayerShell.Window.margins.left: Math.ceil(cutout.left)
    LayerShell.Window.margins.right: Math.ceil(cutout.right)
    title: "Crumpet PIN"
    color: Look.ground
    visible: false

    /// { title, text, trouble, does(pin), leaves(), least }. It stays until done() or the next ask().
    function ask(what) { heading = what.title; text = what.text || ""; trouble = what.trouble || ""; does = what.does; leaves = what.leaves || null; least = what.least || 4; typed = ""; checking = late = false; visible = true }
    function done() { visible = false; typed = ""; checking = late = false; does = leaves = null }
    // Whoever put the phone down may have typed one PIN already, and somebody else could go on from there.
    Timer { id: alone; interval: 120000; running: pad.visible; onTriggered: pad.leave() }
    onTypedChanged: if (visible && typed) alone.restart()
    /// The question is over. Without a PIN having been sent it took too long, which systemd
    /// decides after 25 seconds: then it stays, or the next digit would be a touch on the app below.
    function over() {
        if (!visible || checking) { done(); return }
        typed = ""; late = true; does = leaves = null
        trouble = qsTr("Nothing was done, because it took too long. Try it again from where you were.")
    }
    function leave() { const then = leaves; done(); if (then) then() }
    function submit() { if (typed.length < least || checking || late) return; const pin = typed; typed = ""; trouble = ""; checking = true; does(pin) }
    readonly property bool wide: width > height

    MouseArea { anchors.fill: parent }
    Column {
        id: words
        // What it is for has to be seen, however large the letters. The list below it gets what is left.
        readonly property real room: pad.wide ? pad.height * 0.8 - 20 * Look.u : keys.y - 40 * Look.u
        readonly property real below: room - what.height - dots.height - 2 * spacing
        width: (pad.wide ? pad.width / 2 : pad.width) - 48 * Look.u
        x: 24 * Look.u
        y: pad.wide ? pad.height * 0.2 : keys.y - height - 30 * Look.u
        spacing: 10 * Look.u
        Words { id: what; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: pad.heading; textFormat: Text.PlainText; wrapMode: Text.Wrap; maximumLineCount: 5; font { pixelSize: (text.length > 40 ? 18 : 21) * Look.u; weight: Font.DemiBold } }
        Words {
            width: parent.width; horizontalAlignment: Text.AlignHCenter
            readonly property int lines: Math.min(5, Math.floor((words.below - (why.visible ? why.height + words.spacing : 0)) / (21 * Look.u)))
            visible: lines > 0
            text: pad.text
            color: Look.dim
            wrapMode: Text.Wrap; maximumLineCount: Math.max(1, lines); font.pixelSize: 15 * Look.u
        }
        Words {
            id: why
            width: parent.width; horizontalAlignment: Text.AlignHCenter
            visible: !!text
            text: pad.checking ? qsTr("Checking") : pad.trouble
            color: pad.checking ? Look.dim : Look.bad
            wrapMode: Text.Wrap; maximumLineCount: Math.max(1, Math.min(5, Math.floor(words.below / (21 * Look.u)))); font.pixelSize: 15 * Look.u
        }
        Item {
            id: dots
            width: parent.width; height: 30 * Look.u
            Row {
                anchors.centerIn: parent
                spacing: 12 * Look.u
                Repeater { model: Math.min(16, pad.typed.length); Rectangle { width: 13 * Look.u; height: width; radius: width / 2; color: Look.text } }
            }
        }
    }
    Grid {
        id: keys
        columns: 3
        readonly property real size: Math.max(52 * Look.u, Math.min(74 * Look.u, (pad.wide ? pad.height - 60 * Look.u : pad.height * 0.47) / 4 - spacing))
        spacing: 12 * Look.u
        columnSpacing: 22 * Look.u
        x: (pad.wide ? pad.width * 0.75 : pad.width / 2) - width / 2
        y: pad.wide ? (pad.height - height) / 2 : pad.height - height - 100 * Look.u
        Repeater {
            model: ["1", "2", "3", "4", "5", "6", "7", "8", "9", "left", "0", "check"]
            Rectangle {
                id: key
                required property string modelData
                readonly property bool digit: modelData.length === 1
                readonly property bool works: !pad.late && (modelData !== "check" || (pad.typed.length >= pad.least && !pad.checking))
                width: keys.size; height: width; radius: width / 2
                color: modelData === "check" ? (works ? Look.deepAccent : "#262d3b") : touching.pressed ? "#3b455a" : digit ? "#1a1f2b" : "transparent"
                Accessible.role: Accessible.Button
                Accessible.name: digit ? modelData : modelData === "check" ? qsTr("OK") : qsTr("Delete")
                Words { visible: key.digit; anchors.centerIn: parent; text: key.modelData; color: key.works ? Look.text : Look.dim; font { pixelSize: 27 * Look.u; weight: Font.Medium } }
                Sign { visible: !key.digit; anchors.centerIn: parent; name: key.digit ? "check" : key.modelData; size: 25 * Look.u; colour: key.works ? Look.text : Look.dim }
                // As the finger comes down, so that a fast PIN is not cut short.
                TapHandler { id: touching; onPressedChanged: if (pressed && !pad.late) { if (key.digit) { if (!pad.checking) pad.typed += key.modelData } else if (key.modelData === "check") pad.submit(); else pad.typed = pad.typed.slice(0, -1) } }
            }
        }
    }
    Words {
        x: pad.wide ? pad.width / 4 - width / 2 : (pad.width - width) / 2
        y: pad.height - 62 * Look.u
        text: pad.late ? qsTr("Close") : qsTr("Cancel"); color: Look.accent; font { pixelSize: 16 * Look.u; weight: Font.DemiBold }
        TapHandler { margin: 14 * Look.u; onTapped: pad.leave() }
    }
}
