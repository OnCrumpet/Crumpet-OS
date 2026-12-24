// Asks for digits, over whatever is open: with the arrows and OK, or the number keys of a remote.
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: page
    // Or KWin would bring the home screen up along with it.
    transientParent: null
    LayerShell.Window.scope: "crumpet-pin"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    // As with the quick menu: over an app the keys come from keys.take().
    LayerShell.Window.keyboardInteractivity: windows.works && windows.atHome ? LayerShell.Window.KeyboardInteractivityExclusive : LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    color: Look.ground
    title: "Crumpet PIN"
    visible: false
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    property bool open: false
    property var after: null           // who gets the keys after this, if not the app
    property string heading
    property string text
    property string trouble
    property string typed
    property bool checking: false
    property bool late: false          // nobody waits for the PIN any more
    property var does: null
    property var leaves: null
    property int at: 4                 // the key the remote is on: first the 5, in the middle
    readonly property var pad: ["1", "2", "3", "4", "5", "6", "7", "8", "9", "delete", "0", "check"]
    readonly property int least: 4
    // It names packages, and how many more there are must not be cut off, however large the letters.
    readonly property bool longer: heading.length > 40

    /// { title, text, trouble, does(pin), leaves() }. It stays until done() or the next ask().
    function ask(what) {
        heading = what.title; text = what.text || ""; trouble = what.trouble || ""
        does = what.does; leaves = what.leaves || null
        typed = ""; checking = late = false; at = 4
        giving.stop()
        if (!open) { open = visible = true; keys.take(page, true) }
        body.forceActiveFocus()
        alone.restart()
    }
    /// The question is over. If that was not because of a PIN, this stays and says so: whoever is
    /// typing would otherwise press OK on whatever is under it.
    function over() { if (!open) return; if (checking) done(); else { typed = ""; leaves = null; late = true } }
    function done() {
        if (!open) return
        // Before it goes, or its going would count as leaving it.
        open = checking = late = false
        typed = ""
        does = leaves = null
        visible = false
        alone.stop()
        giving.restart()
    }
    function leave() { const then = leaves; done(); if (then) then() }
    function type(digit) { if (!checking && !late && typed.length < 64) typed += digit }
    function submit() {
        if (typed.length < least || checking || late) return
        const pin = typed
        typed = trouble = ""
        checking = true
        does(pin)
    }
    function hit(key) { if (key === "check") submit(); else if (key === "delete") typed = typed.slice(0, -1); else type(key) }
    // A little later, or the app would get the end of the press that closed this.
    Timer { id: giving; interval: 300; onTriggered: keys.take(page.after) }
    // Nobody is there any more, and the film under it should not stay covered.
    Timer { id: alone; interval: 120000; onTriggered: page.leave() }
    // The TV was unplugged, and KWin took this away with it.
    onVisibleChanged: if (!visible && open) leave()
    // As in QuickMenu.qml.
    onActiveChanged: if (!active) Qt.callLater(() => { if (open) body.forceActiveFocus() })

    Item {
        id: body
        anchors.fill: parent
        focus: true
        // What the arrows are on has to be said to be chosen without seeing. What was typed is not.
        readonly property var spoken: { const key = page.pad[page.at]; return [key === "check" ? qsTr("OK") : key === "delete" ? qsTr("Delete") : key] }
        readonly property var spokenTitle: [page.heading, page.text]
        readonly property var spokenState: [tells.text, page.typed ? qsTr("%1 typed").arg(page.typed.length) : ""]
        Keys.onPressed: event => {
            event.accepted = true
            alone.restart()
            const column = page.at % 3
            // Past the last column lies OK, once there is enough to check.
            if (event.key === Qt.Key_Left) { if (column > 0) page.at-- }
            else if (event.key === Qt.Key_Right) { if (column < 2) page.at++; else if (page.typed.length >= page.least && !event.isAutoRepeat) page.at = page.pad.indexOf("check") }
            else if (event.key === Qt.Key_Up) { if (page.at > 2) page.at -= 3 }
            else if (event.key === Qt.Key_Down) { if (page.at < 9) page.at += 3 }
            else if (event.isAutoRepeat) return
            else if (event.key >= Qt.Key_0 && event.key <= Qt.Key_9) {
                page.type(String(event.key - Qt.Key_0))
                // With the number keys nobody looks at the arrows, and OK is next. From the first one, or an
                // early OK would type the digit that the arrows are on.
                page.at = page.pad.indexOf("check")
            }
            else if (press.isOk(event.key)) page.hit(page.pad[page.at])
            else if (event.key === Qt.Key_Backspace && page.typed) page.hit("delete")
            else if (press.isBack(event.key)) page.leave()
        }
        Press { id: press }

        Column {
            id: words
            anchors { left: parent.left; leftMargin: Look.side; right: pad.left; rightMargin: Look.side; verticalCenter: parent.verticalCenter }
            spacing: 24 * Look.u
            Sign { anchors.left: parent.left; visible: !page.longer; name: "lock"; size: 64 * Look.u; colour: Look.accent }
            Words { width: parent.width; text: page.heading; wrapMode: Text.Wrap; maximumLineCount: 7; font { pixelSize: (page.longer ? 36 : 54) * Look.u; weight: Font.Bold } }
            Words { width: parent.width; text: page.text; color: Look.dim; wrapMode: Text.Wrap; maximumLineCount: page.longer ? 3 : 5; font.pixelSize: 28 * Look.u }
            Item {
                width: parent.width; height: 40 * Look.u
                Row {
                    anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                    spacing: 18 * Look.u
                    Repeater {
                        model: Math.max(page.least, Math.min(20, page.typed.length))
                        Rectangle {
                            required property int index
                            width: 24 * Look.u; height: width; radius: width / 2
                            color: index < page.typed.length ? Look.text : "transparent"
                            border { width: 2 * Look.u; color: index < page.typed.length ? Look.text : "#6b7386" }
                        }
                    }
                }
            }
            // Always as high, so that nothing jumps when there is something else to say.
            Words {
                id: tells
                width: parent.width; height: 136 * Look.u
                text: page.checking ? qsTr("Checking") : page.late ? qsTr("That took too long, so nothing was changed. Go back and start it again.") : page.trouble || qsTr("Back leaves everything as it is.")
                color: page.late || page.trouble && !page.checking ? Look.bad : Look.dim
                wrapMode: Text.Wrap; maximumLineCount: 4; font.pixelSize: 26 * Look.u
            }
        }
        Grid {
            id: pad
            // Numbers lie the same way round everywhere, and so do the arrows between them.
            layoutDirection: page.LayoutMirroring.enabled ? Qt.RightToLeft : Qt.LeftToRight
            columns: 3
            spacing: 20 * Look.u
            anchors { right: parent.right; rightMargin: Look.side; verticalCenter: parent.verticalCenter }
            Repeater {
                model: page.pad
                Rectangle {
                    id: key
                    required property string modelData
                    required property int index
                    readonly property bool digit: modelData.length === 1
                    readonly property bool chosen: page.at === index
                    readonly property bool works: modelData !== "check" || (page.typed.length >= page.least && !page.checking)
                    width: 160 * Look.u; height: 130 * Look.u; radius: 24 * Look.u
                    color: chosen ? Look.text : modelData === "check" && works ? Look.deepAccent : Look.surface
                    Accessible.role: Accessible.Button
                    Accessible.name: digit ? modelData : modelData === "check" ? qsTr("OK") : qsTr("Delete")
                    TapHandler { onTapped: { alone.restart(); page.at = key.index; page.hit(key.modelData) } }
                    Words { visible: key.digit; anchors.centerIn: parent; text: key.modelData; color: key.chosen ? Look.onLight : Look.text; font { pixelSize: 52 * Look.u; weight: Font.Medium } }
                    Sign {
                        visible: !key.digit
                        anchors.centerIn: parent
                        name: key.digit ? "check" : key.modelData
                        size: 46 * Look.u
                        opacity: key.works ? 1 : 0.4
                        colour: key.chosen ? Look.onLight : Look.text
                    }
                }
            }
        }
    }
}
