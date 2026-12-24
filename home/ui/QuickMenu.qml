// Over whatever is on the screen, from the right, while Home is held: what one needs without
// leaving the film.
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: menu
    signal settings
    signal other                       // somebody else wants to watch
    readonly property var child: family.child
    // Or KWin would bring the home screen up along with it.
    transientParent: null
    LayerShell.Window.scope: "crumpet-menu"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    // The app under it keeps the keyboard, so that a film goes on. The keys are taken by keys.take().
    // Over the home screen it needs the keyboard: Qt gives the focus to one window of a program.
    LayerShell.Window.keyboardInteractivity: windows.works && windows.atHome ? LayerShell.Window.KeyboardInteractivityExclusive : LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    color: "transparent"
    title: "Crumpet menu"
    visible: false
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    property bool open: false
    property bool keysElsewhere: false  // something else that covers the app has them by now
    readonly property var front: windows.atHome || !windows.open.length ? null : windows.open[0]

    function show() { sheetless(); giving.stop(); open = true; visible = true; keys.take(menu); lines.toFirst(); lines.forceActiveFocus() }
    function hide() { if (open) { open = false; giving.restart() } }
    // A little later, or the app would get the end of the press that closed the menu.
    Timer { id: giving; interval: 300; onTriggered: if (!menu.keysElsewhere) keys.take(null) }
    // The TV was unplugged, and KWin took the menu away with it.
    onVisibleChanged: if (!visible) hide()
    function sheetless() { sure = "" }
    property string sure: ""           // the line that was pressed once and asks again

    readonly property var list: {
        const list = []
        const go = then => () => { menu.hide(); then() }
        if (front) {
            list.push({ label: qsTr("Home screen"), sign: "home", run: go(() => windows.goHome()) })
            // Which site is open in Browser is not known here, and to who came for that it is the app.
            const close = front.id === "io.github.oncrumpet.browser" ? qsTr("Close this app") : qsTr("Close %1").arg(front.name)
            list.push({ label: close, sign: "close", run: go(() => windows.close(front.window)) })
        }
        if (sound.works) {
            list.push({ kind: "slider", label: qsTr("Volume"), sign: sound.muted ? "silent" : "sound", value: sound.muted ? 0 : sound.volume,
                        change: by => sound.step(by * 5), run: () => sound.mute() })
            const outputs = sound.outputs
            if (outputs.length > 1) {
                const at = outputs.findIndex(o => o.used)
                list.push({ label: qsTr("Sound from"), about: at >= 0 ? outputs[at].name : "", sign: "sound", run: () => sound.use(outputs[(at + 1) % outputs.length].id) })
            }
        }
        const others = windows.open.slice(front ? 1 : 0)
        if (others.length) list.push({ kind: "head", label: qsTr("Also open") })
        for (const app of others) list.push({ label: app.name, icon: app.icon, run: go(() => windows.goTo(app.window)) })
        list.push({ kind: "head", label: qsTr("This device") })
        if (family.children.length) list.push({ label: child ? qsTr("Somebody else") : qsTr("Who is watching"), sign: "people", run: go(() => menu.other()) })
        if (!child) list.push({ label: qsTr("Settings"), sign: "settings", run: go(() => menu.settings()) })
        list.push({ label: qsTr("Sleep"), sign: "sleep", run: go(() => device.sleep()) })
        const twice = (name, label, sign, does) => list.push({ label: sure === name ? qsTr("Press again: %1").arg(label) : label, sign: sign, danger: sure === name,
            run: () => { if (sure === name) does(); else sure = name } })
        twice("restart", qsTr("Restart"), "restart", () => device.restart())
        twice("off", qsTr("Turn off"), "power", () => device.turnOff())
        return list
    }

    Rectangle {
        anchors.fill: parent
        color: "#05070b"
        opacity: menu.open ? 0.5 : 0
        Behavior on opacity { NumberAnimation { duration: Look.smooth } }
        TapHandler { onTapped: menu.hide() }
    }
    Rectangle {
        id: panel
        width: 640 * Look.u
        height: parent.height - 64 * Look.u
        y: 32 * Look.u
        // Held to the edge, so that it does not travel there when the menu gets its size.
        anchors { right: parent.right; rightMargin: away }
        property real away: menu.open ? 32 * Look.u : -width
        radius: 32 * Look.u
        color: Look.panel
        border { width: 1; color: Look.line }
        Behavior on away {
            NumberAnimation {
                duration: Look.smooth
                easing.type: Easing.OutCubic
                // Gone only when it has slid out, and the keys go back to the app then.
                onRunningChanged: if (!running && !menu.open) menu.visible = false
            }
        }
        onAwayChanged: if (device.calm && !menu.open) menu.visible = false
        Column {
            id: head
            x: 44 * Look.u
            y: 40 * Look.u
            width: parent.width - 88 * Look.u
            Words { anchors.left: parent.left; text: device.time; font { pixelSize: 64 * Look.u; weight: Font.Bold; features: { "tnum": 1 } } }
            Words { anchors.left: parent.left; text: device.date; color: Look.dim; font.pixelSize: 26 * Look.u }
            Row {
                anchors.left: parent.left
                visible: menu.child !== null && menu.child.left !== null
                topPadding: 20 * Look.u
                spacing: 18 * Look.u
                TimeLeft { width: 56 * Look.u; seconds: menu.child ? menu.child.left : null }
                Words { anchors.verticalCenter: parent.verticalCenter; text: menu.child ? qsTr("%1 left").arg(Child.lasts(menu.child.left)) : ""; font { pixelSize: 28 * Look.u; weight: Font.DemiBold } }
            }
        }
        Lines {
            id: lines
            focus: true
            lineHeight: 76 * Look.u
            anchors { top: head.bottom; topMargin: 28 * Look.u; bottom: parent.bottom; bottomMargin: 28 * Look.u; left: parent.left; right: parent.right; leftMargin: 28 * Look.u; rightMargin: 28 * Look.u }
            list: menu.list
            onCurrentIndexChanged: menu.sure = ""
            onBack: menu.hide()
        }
    }
}
