// A list to go through with a remote: settings, the quick menu, choices. Each line is
//   { label, about, sign, icon, kind, value, danger, run, change }
// kind: "" (run it), "go" (leads on), "switch" and "choice" (value: on or off), "slider"
// (value: 0 to 100, changed with left and right by change(+-1)), "media" (what plays: value, before
// and after say what it can do), "says" (only tells something), "head" (a heading). tint: the sign
// keeps this colour. With `heard`, a line that only tells something lights up. One without run() can
// be stood on: it keeps the place of one that comes back. With `letter`, left and right go from one
// letter to the next, see lettered(). `letters` is how much larger than usual its label is written.
import QtQuick

ListView {
    id: view
    property var list: []
    property var shown: []
    property real lineHeight: 84 * Look.u
    /// Lines of one short word each, which are never higher than lineHeight.
    property bool snug: false
    /// Up on the first line leads to the last one, and Down back. For a list that is in view as a whole.
    /// Not to one in red: it stands last to be out of the way.
    property bool round: false
    /// While true a press does nothing. For a page that has just come by itself, under a second tap.
    property bool deaf: false
    /// Somebody has pressed something here. For a page that may only then not put the remote elsewhere.
    property bool used: false
    signal back
    spacing: 8 * Look.u
    clip: true
    highlightMoveDuration: Look.smooth
    highlightMoveVelocity: -1
    highlightRangeMode: ListView.ApplyRange
    preferredHighlightBegin: height * 0.2
    preferredHighlightEnd: height * 0.8
    // step() moves it. The list's own way would also stop on a title above the first line.
    keyNavigationEnabled: false
    property int stay: 0
    property string stayLabel: ""
    onStayChanged: stayLabel = list[stay] ? list[stay].label : ""

    /// For Reader.qml. What only tells something is never chosen, so the line next to it brings it along.
    readonly property var spoken: {
        const line = list[currentIndex]
        if (!line || !stops(line)) return []
        const tells = one => [one.label, one.about, one.kind === "head" ? "" : one.says]
        const all = some => [].concat(...some.map(tells))
        let from = currentIndex, to = currentIndex + 1
        while (from > 0 && !stops(list[from - 1])) from--
        if (!list.slice(to).some(stops)) to = list.length
        const state = line.kind === "slider" ? line.says || Math.round(line.value) + "%"
            : line.kind === "switch" ? line.value ? qsTr("Switched on") : qsTr("Switched off") : line.kind === "choice" && line.value ? qsTr("Chosen") : ""
        return [line.label, state, ...(line.kind === "slider" ? [line.about] : tells(line).slice(1)), ...all(list.slice(from, currentIndex)), ...all(list.slice(currentIndex + 1, to))]
    }
    function stops(line) { return line && line.kind !== "head" && line.kind !== "says" }
    function toFirst() {
        const first = list.findIndex(stops)
        currentIndex = stay = Math.max(0, first)
        stayLabel = list[stay] ? list[stay].label : ""
        positionViewAtBeginning()
    }
    /// To the one with this label, or to the first.
    function toLine(label) {
        const at = list.findIndex(line => stops(line) && line.label === label)
        if (at < 0) { toFirst(); return }
        currentIndex = stay = at
        stayLabel = label
        positionViewAtIndex(at, ListView.Contain)
    }
    /// To what is chosen now, in a list of choices, or to the first.
    function toUsed() {
        const used = list.findIndex(line => line.kind === "choice" && line.value)
        if (used < 0) { toFirst(); return }
        currentIndex = stay = used
        stayLabel = list[stay].label
        positionViewAtIndex(used, ListView.Center)
    }
    function step(by, held) {
        for (let i = currentIndex + by; i >= 0 && i < list.length; i += by)
            if (stops(list[i])) { currentIndex = stay = i; Look.click("move"); return true }
        // Held, it would never come to rest.
        if (round && !held)
            for (let i = by < 0 ? list.length - 1 : 0; i !== currentIndex; i += by)
                if (stops(list[i])) {
                    if (list[i].danger) continue
                    currentIndex = stay = i; Look.click("move"); return true
                }
        if (by < 0) positionViewAtBeginning()
        // What only tells something can come after the last line, and has to be seen too.
        const end = originY + Math.max(0, contentHeight - height)
        if (by > 0 && contentY < end - 1) {
            onward.from = contentY
            onward.to = Math.min(end, contentY + height * 0.6)
            onward.restart()
            return true
        }
        return false
    }
    /// A long list with a title over each letter.
    function lettered(lines) {
        const all = []
        let last = ""
        for (const line of lines) {
            if (line.letter && line.letter !== last) all.push({ kind: "head", label: last = line.letter })
            all.push(line)
        }
        return all
    }
    /// To the first line under the next letter, or under this one and then the one before it.
    function leap(by) {
        const first = i => i >= 0 && i < list.length && stops(list[i]) && (!list[i - 1] || list[i - 1].letter !== list[i].letter)
        for (let i = currentIndex + by; i >= 0 && i < list.length; i += by)
            if (first(i)) return leapTo(i)
    }
    /// What is typed on a real keyboard: "g" for Germany.
    function leapToLetter(typed) {
        const at = list.findIndex(line => line.letter && line.letter.toLowerCase() === typed.toLowerCase() && stops(line))
        if (at >= 0) leapTo(at)
        return at >= 0
    }
    function leapTo(at) {
        currentIndex = stay = at
        stayLabel = list[at].label
        // With its letter over it.
        positionViewAtIndex(Math.max(0, at - 1), ListView.Beginning)
        Look.click("move")
    }
    /// Held, it would go through a whole list of songs.
    function changeLine(line, by, held) { if (line.kind !== "media" || !held) line.change(by) }
    // The list is made anew whenever something in it changes. The remote stays on the same line,
    // also when that line has moved, or in the same place when the line is gone. A new model
    // starts at its top, so the line is put back where the person was looking.
    // While the lines are the same ones and only say something else, they stay: a new one lights up
    // slowly, and after each press on the volume its words were dark on dark for a moment.
    onListChanged: {
        const were = shown
        if (were.length === list.length && list.every((line, i) => line.label === were[i].label && line.kind === were[i].kind)) { shown = list; return }
        const seat = currentItem ? currentItem.y - contentY : -1
        // As many lines as before are filled anew, and the chosen one stays chosen all the while. The quick
        // menu forgets that "Turn off" was pressed once when the remote leaves that line.
        if (were.length === list.length) shown = list
        else { model = 0; shown = list; model = list.length }
        // Two can have the same words, as the times of school days and of days off: then the second stays the second.
        const alike = lines => lines.map((line, i) => line.label === stayLabel && stops(line) ? i : -1).filter(i => i >= 0)
        const before = alike(were).filter(i => i < stay).length, now = alike(list)
        const same = list[stay] && list[stay].label === stayLabel ? stay : now.length ? now[Math.min(before, now.length - 1)] : -1
        currentIndex = Math.max(0, Math.min(same < 0 ? stay : same, list.length - 1))
        stay = currentIndex
        stayLabel = list[stay] ? list[stay].label : ""  // It may say something else now.
        if (list.length && !stops(list[currentIndex])) toFirst()
        else if (seat >= 0 && list.length) {
            forceLayout()
            positionViewAtIndex(currentIndex, ListView.Beginning)
            if (currentItem) contentY = Math.max(originY, Math.min(originY + Math.max(0, contentHeight - height), currentItem.y - seat))
        }
    }
    // A list can end just where its room does, and look complete.
    Sign {
        parent: view.parent
        visible: view.visible && view.contentY + view.height < view.originY + view.contentHeight - 1
        name: "down"; size: 26 * Look.u; colour: Look.text
        x: view.x + (view.width - width) / 2
        y: view.y + view.height + 2 * Look.u
    }
    NumberAnimation { id: onward; target: view; property: "contentY"; duration: Look.smooth; easing.type: Easing.OutCubic }
    Press { id: press }
    Keys.onPressed: event => {
        used = true
        const line = list[currentIndex]
        if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) event.accepted = step(event.key === Qt.Key_Down ? 1 : -1, event.isAutoRepeat)
        else if ((event.key === Qt.Key_Left || event.key === Qt.Key_Right) && line && (line.kind === "slider" || line.kind === "media")) {
            changeLine(line, event.key === Qt.Key_Right ? 1 : -1, event.isAutoRepeat)
            event.accepted = true
        } else if ((event.key === Qt.Key_Left || event.key === Qt.Key_Right) && line && line.letter) {
            leap(event.key === Qt.Key_Right ? 1 : -1)
            event.accepted = true
        } else if (press.isOk(event.key) && line && stops(line)) {
            event.accepted = true
            if (!event.isAutoRepeat && line.run && !deaf) { Look.click("ok"); line.run() }
        } else if (press.isBack(event.key) && !event.isAutoRepeat) {
            event.accepted = true
            Look.click("back")
            back()
        }
    }
    delegate: Item {
        id: line
        required property int index
        readonly property var modelData: view.shown[index] || ({})
        readonly property bool chosen: ListView.isCurrentItem && view.activeFocus && view.stops(modelData)
        readonly property color ink: chosen ? Look.onLight : modelData.danger ? Look.bad : Look.text
        width: ListView.view.width
        height: modelData.kind === "head" ? 64 * Look.u : view.snug ? view.lineHeight : Math.max(view.lineHeight, words.height + 34 * Look.u)
        Accessible.role: Accessible.ListItem
        Accessible.name: modelData.label
        TapHandler { enabled: view.stops(line.modelData); onTapped: { if (view.deaf) return; view.used = true; view.currentIndex = view.stay = line.index; view.forceActiveFocus(); if (line.modelData.run) line.modelData.run() } }
        Rectangle {
            anchors.fill: parent
            radius: 16 * Look.u
            visible: line.modelData.kind !== "head"
            color: line.chosen ? Look.text : line.modelData.kind === "says" && !line.modelData.heard ? "transparent" : Look.plate
            border { width: Look.contrast && line.modelData.kind !== "says" ? 2 * Look.u : 0; color: Look.line }
            // At once, as the words on it: white words were on white while it faded, for longer where drawing is slow.
        }
        Item {
            id: mark
            anchors { left: parent.left; leftMargin: 26 * Look.u }
            width: line.modelData.sign || line.modelData.icon ? 36 * Look.u : 0
            height: 36 * Look.u
            anchors.verticalCenter: parent.verticalCenter
            Sign { visible: !!line.modelData.sign; name: line.modelData.sign || ""; colour: line.modelData.heard ? Look.accent : line.modelData.tint || line.ink; size: 36 * Look.u }
            Image {
                visible: !!line.modelData.icon
                anchors.centerIn: parent
                width: 46 * Look.u; height: width
                sourceSize: Qt.size(Math.ceil(width), Math.ceil(width))
                source: line.modelData.icon ? Look.icon(line.modelData.icon) : ""
            }
        }
        Column {
            id: words
            anchors {
                left: mark.right; leftMargin: mark.width ? 24 * Look.u : line.modelData.kind === "head" ? -18 * Look.u : 0
                right: end.left; rightMargin: 20 * Look.u
                verticalCenter: parent.verticalCenter; verticalCenterOffset: line.modelData.kind === "head" ? 8 * Look.u : 0
            }
            spacing: 4 * Look.u
            Words {
                width: parent.width
                text: line.modelData.label
                color: line.modelData.kind === "head" ? Look.dim : line.ink
                font { pixelSize: (line.modelData.kind === "head" ? 26 : 30) * (line.modelData.letters || 1) * Look.u; weight: line.modelData.kind === "head" ? Font.DemiBold : Font.Medium }
                wrapMode: Text.Wrap
                maximumLineCount: line.modelData.kind === "says" ? 6 : 2
            }
            Words {
                width: parent.width
                visible: text !== ""
                text: line.modelData.about || ""
                color: line.chosen ? (Look.contrast ? Look.onLight : "#474e5e") : Look.dim
                font.pixelSize: 25 * Look.u
                wrapMode: Text.Wrap
                // Enough for what a PIN is for, in French with large letters on a phone.
                maximumLineCount: 10
            }
        }
        Row {
            id: end
            anchors { right: parent.right; rightMargin: 26 * Look.u; verticalCenter: parent.verticalCenter }
            spacing: 18 * Look.u
            Rectangle { // on and off
                visible: line.modelData.kind === "switch"
                width: 68 * Look.u; height: 38 * Look.u; radius: height / 2
                color: line.modelData.value ? Look.deepAccent : line.chosen ? "#9aa1b0" : "#454c5c"
                Rectangle {
                    width: 30 * Look.u; height: width; radius: width / 2; color: "white"
                    y: 4 * Look.u
                    x: line.modelData.value ? parent.width - width - 4 * Look.u : 4 * Look.u
                }
            }
            Rectangle { // how much
                visible: line.modelData.kind === "slider"
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(220 * Look.u, line.width * 0.22); height: 12 * Look.u; radius: height / 2
                color: line.chosen ? "#c4c9d4" : "#454c5c"
                Rectangle {
                    width: Math.max(parent.height, parent.width * (line.modelData.value || 0) / 100)
                    height: parent.height; radius: height / 2; color: Look.deepAccent
                    Behavior on width { NumberAnimation { duration: Look.quick } }
                }
            }
            Row { // what plays: the one before, stop or go on, and the next
                visible: line.modelData.kind === "media"
                LayoutMirroring.enabled: false      // Players are the same way round everywhere.
                LayoutMirroring.childrenInherit: true
                anchors.verticalCenter: parent.verticalCenter
                spacing: 16 * Look.u
                Sign { visible: !!line.modelData.before; name: "previous"; colour: line.ink; size: 30 * Look.u; anchors.verticalCenter: parent.verticalCenter }
                Sign { name: line.modelData.value ? "pause" : "go"; colour: line.ink; size: 38 * Look.u; anchors.verticalCenter: parent.verticalCenter }
                Sign { visible: !!line.modelData.after; name: "next"; colour: line.ink; size: 30 * Look.u; anchors.verticalCenter: parent.verticalCenter }
            }
            Words {
                visible: text !== ""
                width: Math.min(implicitWidth, line.width * 0.45)
                text: line.modelData.kind === "slider" ? (line.modelData.says || Math.round(line.modelData.value) + "%") : line.modelData.says || ""
                color: line.chosen ? (Look.contrast ? Look.onLight : "#474e5e") : Look.dim
                font { pixelSize: 26 * Look.u; features: { "tnum": 1 } }
                anchors.verticalCenter: parent.verticalCenter
            }
            Sign { visible: line.modelData.kind === "choice" && !!line.modelData.value; name: "check"; colour: line.chosen ? Look.onLight : Look.accent; anchors.verticalCenter: parent.verticalCenter }
            Sign { visible: line.modelData.kind === "go"; name: line.LayoutMirroring.enabled ? "left" : "right"; colour: line.chosen ? Look.onLight : Look.dim; size: 28 * Look.u; anchors.verticalCenter: parent.verticalCenter }
        }
    }
}
