// Over whatever is on the screen, from the right, while Home is held: what one needs without
// leaving the film.
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: menu
    signal settings
    signal wantsMessages
    signal wantsHelp
    signal other                       // somebody else wants to watch
    readonly property var child: family.child
    // Or KWin would bring the home screen up along with it.
    transientParent: null
    LayerShell.Window.scope: "crumpet-menu"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    // The app under it keeps the keyboard, so that a film goes on. The keys are taken by keys.take().
    // Over the home screen it needs the keyboard: Qt gives the focus to one window of a program. Over a game
    // as well, until the menu is gone: a game that loses it stops, and nobody dies behind the menu.
    LayerShell.Window.keyboardInteractivity: windows.works && !asksAnew.running && (windows.atHome ? open : stops && (open || giving.running)) ? LayerShell.Window.KeyboardInteractivityExclusive : LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    color: "transparent"
    title: "Crumpet menu"
    visible: false
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    property bool open: false
    signal lookAround                  // with the magnifier
    property bool keysElsewhere: false  // something else that covers the app has them by now
    // As it was when the menu came. A window that opens behind it would add lines while somebody
    // counts their way down, and three presses would end on "Turn off" instead of "Settings".
    property bool atHome: true
    property var opened: []
    property var systems: []          // systems that are also on this device
    property bool stops: false        // the app under it is a game that this makes stop
    property bool aside: false        // and nobody steers it with a pointer
    property bool plays: false
    property var played: ({})
    property bool apart: false        // the small picture has its place on the home screen, and is in no corner
    property int messages: 0          // how many there are, for the line that leads to them
    property int letters: 0           // and how many there were when the menu came
    property bool chose: false        // there was more than one place for the sound
    readonly property var front: atHome || !opened.length ? null : opened[0]

    // What is open first: the line of the app before this one would go for a moment, and with it the remote.
    function look() { opened = [...windows.open]; systems = device.others; atHome = windows.atHome; apart = corner.atHome.width > 0; stops = !!front?.id && pointer.stopsUnderMenu(front.id); aside = stops && !pointer.fits(front.id) }
    // An app that was still starting came up under it. Without this the menu went on as over the home screen, with nothing to close the app.
    // The remote stays on its line, or goes to the first one if nobody has pressed anything yet: "Volume" is
    // the first over the home screen, and who is at it would leave the app with the next press. The same once a window that only said "loading" is gone.
    readonly property bool came: open && !windows.atHome && windows.open.length > 0 && windows.open[0].window === windows.front
        && (!front || !windows.open.some(one => one.window === front.window))
    onCameChanged: if (came) Qt.callLater(() => {
        if (!came) return
        // Another app has taken the place of the one that somebody was about to close.
        const close = line => line && line.sign === "close", was = close(lines.list[lines.currentIndex]) ? front?.id : undefined
        sure = ""
        look()
        if (!lines.used || (was !== undefined && was !== front?.id)) lines.toFirst()
    })
    // A slow disk may have come after the home screen. What is found now has its line the next time.
    function show() { look(); letters = messages; device.lookForOthers(); plays = canPlay; played = playing.now; chose = sound.outputs.length > 1; magnifier.look(); batteries.look(); sheetless(); giving.stop(); open = true; visible = true; keys.take(menu); lines.toFirst(); lines.used = false; lines.forceActiveFocus() }
    // The game shows its own menu now. The remote would begin on what is under the pointer, such as "start again".
    function hide() { if (open) { if (aside) pointer.outOfTheWay(); open = false; giving.restart() } }
    // A little later, or the app would get the end of the press that closed the menu.
    Timer { id: giving; interval: 300; onTriggered: if (!menu.keysElsewhere) keys.take(null) }
    // The game ended under the menu, and KWin gave the keyboard to the home screen or another app. It comes back only to who asks anew.
    Timer { id: asksAnew; interval: 100 }
    readonly property string over: windows.front
    onOverChanged: if (stops && open) asksAnew.start()
    // The TV was unplugged, and KWin took the menu away with it.
    onVisibleChanged: if (!visible) hide()
    // An app that was still starting came up under it and got the keyboard. The keys come here all
    // the same, but Qt would no longer show where the remote is.
    onActiveChanged: if (!active) Qt.callLater(() => { if (open) lines.forceActiveFocus() })
    function sheetless() { sure = ""; choosing = false; leaving = false; inside = "" }
    property string inside: ""         // "bedtime" while the minutes of the sleep timer are chosen
    function showBedtime() { show(); inside = "bedtime"; lines.toUsed() }
    signal endsAt(int minutes)         // what was chosen there
    property bool choosing: false      // which of the open apps is to be the small second picture
    property bool leaving: false       // which of the other systems to restart into
    property string sure: ""           // the line that was pressed once and asks again

    readonly property var charges: {
        const known = bluetooth.devices.filter(d => d.connected && d.battery >= 0).map(d => ({ name: d.name, sign: d.sign, percent: d.battery, charging: false, about: false }))
        // The kernel names a controller by its address, and Bluetooth may have told of the same one.
        const told = bluetooth.devices.filter(d => d.connected && d.battery >= 0).map(d => d.id.slice(-17).replace(/_/g, ":").toLowerCase())
        const others = batteries.list.filter(b => !told.some(address => b.id.toLowerCase().includes(address)))
        return [...others.map(b => Object.assign({}, b, { name: b.name || qsTr("Controller") })), ...known]
    }
    // A child goes on with their own apps only, not with what a grown-up left paused. An app that is
    // still open for somebody else has no window here.
    readonly property bool canPlay: {
        const now = playing.now
        return !!(now.title || now.app) && (family.who === "grown" || child !== null && child.apps.includes(now.id) && !!windows.windowOf(now.id))
    }
    // Over an app they come before the lines that are not always there: with the largest letters only the
    // first few are in view.
    function soundLines() {
        // While a card changes over there is no sound for a moment, and the remote stays on the line that did it.
        if (!sound.works && !chose) return []
        const lines = [{ kind: "slider", label: qsTr("Volume"), sign: sound.muted ? "silent" : "sound", value: sound.muted ? 0 : sound.volume,
                         change: by => sound.step(by * 5), run: () => sound.mute() }]
        const outputs = sound.outputs
        if (chose || outputs.length > 1) {
            const at = outputs.findIndex(o => o.used)
            lines.push({ label: qsTr("Sound from"), about: at >= 0 ? [outputs[at].name, outputs[at].own].filter(name => name).join(" · ") : "", sign: "sound",
                         run: () => { if (outputs.length > 1) sound.use(outputs[(at + 1) % outputs.length].id) } })
        }
        // During a film is when one misses it.
        if (night.able) lines.push({ kind: "switch", label: qsTr("Softer loud sounds"), sign: "moon", value: night.on, run: () => night.on = !night.on })
        return lines
    }
    readonly property var fitting: opened.filter(app => corner.may(app.window))
    /// The small second picture, or what makes one. A child has none: their time is counted by what is in front.
    function smallLines(go) {
        if (child) return []
        const its = corner.now
        if (its.window) {
            const now = playing.small
            return [{ kind: "head", label: qsTr("Small picture") },
                { label: front && corner.may(front.window) ? qsTr("Change places") : qsTr("Make it large"), about: its.name, icon: its.icon, run: go(() => corner.swap()) },
                { kind: "switch", label: qsTr("Hear the small one too"), sign: corner.heard ? "sound" : "silent", value: corner.heard, run: () => corner.heard = !corner.heard },
                ...(now.app || now.title ? [{ kind: "media", label: now.title || now.app, about: "", sign: "film", value: now.plays, before: false, after: false, change: () => {}, run: () => playing.toggleSmall() }] : []),
                // Nobody would see it move there.
                ...(menu.apart ? [] : [{ label: qsTr("Move it to another corner"), sign: "move", run: () => corner.move() }]),
                { label: qsTr("Close %1").arg(its.name), sign: "close", run: go(() => corner.close()) }]
        }
        // Two websites in the window of one app: only that can tell them apart.
        if (corner.within) return [{ label: qsTr("Small picture"), sign: "corner", about: qsTr("Change places, hear it too, move it or close it."), run: go(() => corner.steer()) }]
        if (!fitting.length) return []
        const one = fitting.length === 1
        return [{ kind: one ? "" : "go", label: qsTr("Small picture in a corner"), sign: "corner",
            about: one ? qsTr("%1 goes on small, beside whatever you open next.").arg(fitting[0].name) : qsTr("One app goes on small, beside another."),
            run: one ? go(() => corner.begin(fitting[0].window)) : () => { choosing = true; lines.toFirst() } }]
    }
    readonly property var list: {
        const list = []
        const go = then => () => { menu.hide(); then() }
        const twice = (name, label, sign, does, about) => list.push({ label: sure === name ? qsTr("Press again: %1").arg(label) : label, about: about || "", sign: sign, danger: sure === name,
            run: () => { if (sure === name) does(); else sure = name } })
        const into = (system, about) => twice("into " + system.id, qsTr("Restart into %1").arg(system.name), "restart", () => device.restartInto(system.id), about)
        if (leaving) {
            list.push({ kind: "head", label: qsTr("Only this time. After that, this device starts as usual.") })
            for (const system of systems) into(system, system.disk)
            return list
        }
        if (inside === "bedtime") return Bedtimes.lines(bedtime, bells.alarms.some(one => one.on), minutes => { menu.hide(); bedtime.set(minutes); menu.endsAt(minutes) })
        if (choosing) return [{ kind: "head", label: qsTr("Which one should be small?") },
            ...fitting.map(app => ({ label: app.name, icon: app.icon, about: front && app.window === front.window ? qsTr("Then choose what to see large.") : "", run: go(() => corner.begin(app.window)) }))]
        if (front) {
            list.push({ label: qsTr("Home screen"), sign: "home", run: go(() => windows.goHome()) })
            // Which site is open in Browser is not known here, and to who came for that it is the app.
            // Not the name of this one window, since all of the app's are closed.
            const close = front.id === "io.github.oncrumpet.browser" || !front.app ? qsTr("Close this app") : qsTr("Close %1").arg(front.app)
            list.push({ label: close, sign: "close", run: go(() => windows.closeApp(front.window)) })
        }
        if (front) list.push(...soundLines())
        // Crumpet's own apps are made for the arrows, and Crumpet Browser has a pointer of its own.
        if (front?.id && pointer.able && !front.id.startsWith("io.github.oncrumpet."))
            list.push({ kind: "switch", label: qsTr("The arrows move a pointer"), about: qsTr("For apps that need a mouse."), sign: "mouse", value: pointer.fits(front.id), run: go(() => pointer.choose(front.id, !pointer.fits(front.id))) })
        // What played may stop, and its line stays all the same until the menu closes.
        const now = canPlay ? playing.now : played
        if (plays) list.push({ kind: "media", label: now.title || now.app, about: now.by || (now.title ? now.app : ""), sign: "film", value: canPlay && now.plays,
            before: canPlay && now.previous, after: canPlay && now.next, change: by => !canPlay ? undefined : by > 0 ? now.next && playing.next() : now.previous && playing.previous(), run: () => { if (canPlay) playing.toggle() } })
        if (!front) list.push(...soundLines())
        if (magnifier.offered) {
            list.push({ kind: "slider", label: qsTr("Magnifier"), sign: "zoom", value: 100 * magnifier.level / magnifier.most, says: magnifier.level ? Math.round(magnifier.zoom * 10) * 10 + "%" : qsTr("Off"),
                change: by => magnifier.level += by, run: () => magnifier.level = magnifier.level ? 0 : 2 })
            // A pointer that the arrows move takes the picture along by itself, as does what is chosen on the home screen.
            if (magnifier.level && front && !(front.id && pointer.fits(front.id)))
                list.push({ label: qsTr("Look around with the arrows"), sign: "move", run: go(() => menu.lookAround()) })
        }
        list.push(...smallLines(go))
        const others = opened.slice(front ? 1 : 0)
        if (others.length) list.push({ kind: "head", label: qsTr("Also open") })
        for (const app of others) list.push({ label: app.name, icon: app.icon, run: go(() => windows.goTo(app.window)) })
        list.push({ kind: "head", label: qsTr("This device") })
        if (family.children.length) list.push({ label: child ? qsTr("Somebody else") : qsTr("Who is watching"), sign: "people", run: go(() => menu.other()) })
        if (!child) list.push({ label: qsTr("Settings"), sign: "settings", run: go(() => menu.settings()) })
        if (!child && letters) list.push({ label: qsTr("Messages"), sign: "bell", says: String(letters), run: go(() => menu.wantsMessages()) })
        // While it is open it has a line already.
        const isHelp = app => app.id === "io.github.oncrumpet.help"
        if ([...apps.home, ...apps.others, ...apps.allowed].some(isHelp) && !opened.some(isHelp)) list.push({ label: qsTr("Help"), sign: "question", run: go(() => menu.wantsHelp()) })
        list.push({ kind: "go", label: qsTr("Sleep timer"), sign: "timer", says: bedtime.chosen ? qsTr("%1 min").arg(bedtime.left) : "", run: () => { inside = "bedtime"; lines.toUsed() } })
        list.push({ label: qsTr("Sleep"), sign: "sleep", run: go(() => device.sleep()) })
        twice("restart", qsTr("Restart"), "restart", () => device.restart())
        // A child's limits end where another system starts.
        if (family.who === "grown" && systems.length === 1) into(systems[0], qsTr("Only this time. After that, this device starts as usual."))
        else if (family.who === "grown" && systems.length) list.push({ kind: "go", label: qsTr("Restart into another system"), sign: "restart", run: () => { leaving = true; lines.toFirst() } })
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
        // Of what one holds in the hand or wears, while it is connected.
        Column {
            anchors { right: parent.right; rightMargin: 44 * Look.u; verticalCenter: head.verticalCenter }
            spacing: 10 * Look.u
            Repeater {
                model: menu.charges.slice(0, 3)
                Row {
                    id: charge
                    required property var modelData
                    readonly property color ink: modelData.percent <= 20 && !modelData.charging ? Look.bad : Look.dim
                    anchors.right: parent.right
                    spacing: 12 * Look.u
                    Accessible.role: Accessible.StaticText
                    Accessible.name: modelData.name + " " + level.text
                    Sign { name: charge.modelData.sign; colour: charge.ink; size: 30 * Look.u; anchors.verticalCenter: parent.verticalCenter }
                    Words { id: level; color: charge.ink; font { pixelSize: 26 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } }
                        text: charge.modelData.charging ? qsTr("Charging") : !charge.modelData.about ? charge.modelData.percent + "%" : charge.modelData.percent <= 20 ? qsTr("Low") : qsTr("Good") }
                }
            }
        }
        Lines {
            id: lines
            objectName: "lines"
            focus: true
            // Somebody who closes the menu and goes on at once must not turn the sound down in it while it
            // slides out.
            enabled: menu.open
            lineHeight: 76 * Look.u
            anchors { top: head.bottom; topMargin: 28 * Look.u; bottom: parent.bottom; bottomMargin: 28 * Look.u; left: parent.left; right: parent.right; leftMargin: 28 * Look.u; rightMargin: 28 * Look.u }
            list: menu.list
            onCurrentIndexChanged: menu.sure = ""
            onBack: if (menu.inside) { menu.inside = ""; lines.toLine(qsTr("Sleep timer")) } else if (menu.choosing || menu.leaving) { menu.sheetless(); lines.toFirst() } else menu.hide()
        }
    }
}
