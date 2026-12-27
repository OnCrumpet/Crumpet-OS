// Typing with a remote. A real keyboard works too, at any time.
import QtQuick
import "letters.mjs" as Letters

FocusScope {
    id: board
    property string title
    property string about              // said smaller under the title, where there is more to say
    property string text
    property bool secret: false
    property bool seen: false
    property bool pad: false          // only digits, as on a phone
    property bool address: false      // of a computer: often numbers with dots between them
    property int least: 0
    property bool leads: false        // Enter on a real keyboard, or from a phone, ends it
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

    /// The Setup object: it knows the language and the keyboard, and Chinese signs.
    property var knows: null
    readonly property var pages: Letters.pages(knows ? knows.language : "en", knows ? knows.keyboard : "")
    property int page: 0
    readonly property var letters: pages[Math.min(page, pages.length - 1)]
    /// What takes the place of the first row for a moment: letters like the one that was held, or
    /// Chinese words and signs for what was typed.
    property var choices: []
    property int choicesFrom: 0
    /// Gives whole words for what was typed so far, { label, text }, where a list of them can help. They are choices too, and `into` has the
    /// whole text that each one leads to.
    property var likely: null
    property var into: []
    property bool held: false
    property int cameFrom: 0          // the column of the letter
    property int cameFromRow: 0
    /// Typed by its sound, and not yet a Chinese sign.
    property string sound
    readonly property string whole: text + sound
    readonly property real step: (pad ? 176 : 104) * Look.u
    readonly property var keys: pad ? [...["123", "456", "789"].map(line => [...line].map(c => ({ types: c, wide: 1 }))),
        [{ does: "delete", sign: "delete", wide: 1 }, { types: "0", wide: 1 }, { does: "done", label: finishes, wide: 1 }]
    ] : board.rows()
    function rows() {
        const lines = marks ? Letters.signs.map(line => [...line]) : Letters.rowsOf(letters, upper, knows ? knows.keyboard : "")
        if (address && !marks && letters.latin) lines[0] = [...lines[0], "."]
        const wide = lines.some(line => line.length > 10) ? 11 : 10
        const all = lines.map(line => line.map(c => ({ types: c, label: Letters.shown(c), wide: wide / line.length })))
        if (choices.length) {
            const one = wide / 10
            all[0] = shownFrom(choicesFrom).map(at => ({ picks: choices[at], at: at, label: Letters.shown(choices[at]), wide: broad(choices[at], into.length > 0) * one }))
            if (all[0].length < choices.length) all[0].push({ does: "more", sign: "right", wide: one })
        }
        const last = [...(marks || !letters.shift ? [] : [{ does: "shift", sign: letters.upName ? "" : "shift", label: letters.upName || "", on: upper }]),
            ...(pages.length > 1 && !marks ? [{ does: "page", label: pages[(page + 1) % pages.length].name }] : []),
            { does: "marks", label: marks ? letters.name : "#+=" }, ...(secret ? [{ does: "see", sign: "eye", on: seen }] : []),
            { does: "delete", sign: "delete" }, { does: "done", label: finishes }]
        const each = last.length > 5 ? 1.35 : 1.5
        last.forEach(key => key.wide = each)
        last.splice(-2, 0, { types: " ", label: qsTr("space"), wide: wide - each * last.length })
        return [...all, last]
    }
    /// As many keys as the word needs, one for up to two signs. Most letters are narrower than those.
    function broad(word, letters) { return Math.min(9, Math.max(1, letters && !/[\u1100-\u11ff\u2e80-\uffdc]/.test(word) ? 0.6 + 0.19 * word.length : 0.4 + 0.32 * word.length)) }
    /// Which choices there is room for, from this one on.
    function shownFrom(at) {
        let room = 9
        const some = []
        for (; at < choices.length && (room -= broad(choices[at], into.length > 0)) > -0.01; at++) some.push(at)
        return some
    }
    /// Each key when one comes to it, and what was typed, but of a password only how much.
    readonly property var spoken: {
        const key = (keys[row] || [])[column]
        return !key ? [] : [key.does === "shift" ? key.label || qsTr("Capital letters") : key.does === "page" ? qsTr("Other letters") : key.does === "more" ? qsTr("More") : key.does === "marks" ? marks ? qsTr("Letters") : qsTr("Signs") : key.does === "delete" ? qsTr("Delete") : key.does === "see" ? qsTr("Show what is typed") : key.label || key.types || key.picks, key.does === "shift" || key.does === "see" ? key.on ? qsTr("Switched on") : qsTr("Switched off") : ""]
    }
    /// How far something is can stand there. It is not read again for each number.
    property string aboutAloud
    onAboutChanged: { const plain = text => text.replace(/\d+/g, ""); if (plain(about) !== plain(aboutAloud)) aboutAloud = about }
    readonly property var spokenTitle: about ? [title, aboutAloud] : title
    /// Also while a password can be seen: who is near may not see the screen, but would hear it.
    readonly property var spokenState: [!whole ? "" : secret ? qsTr("%1 typed").arg(whole.length) : whole, early ? atLeast : ""]
    readonly property string atLeast: (pad ? qsTr("At least %1 digits") : qsTr("At least %1 characters")).arg(least)
    /// Done was pressed too early. It is on the screen anyway, but has to be said.
    property bool early: false
    onWholeChanged: early = false
    function ask(what) {
        title = what.title; about = typeof what.about === "function" ? Qt.binding(what.about) : what.about || ""; aboutAloud = about; secret = !!what.secret; pad = !!what.pad; address = !!what.address; least = what.least || 0; leads = !!what.leads; done = what.done; likely = what.likely || null
        no = what.no || null; topic = what.topic || ""; finishes = what.finish || qsTr("Join")
        text = what.text || ""; sound = ""; settled = null; asLetters = false; old = true; seen = early = false; capital = !!what.capital; marks = false
        // A name is written in one's own letters, and so is what somebody looks for (`own`), a password hardly ever.
        const latin = pages.findIndex(one => one.latin)
        page = capital || what.own || latin < 0 ? 0 : latin
        upper = startsLarge()
        forget()
        // The 5 in the middle, or the first letter or digit.
        row = pad ? 1 : what.digits || !letters.rows[0].startsWith("1") ? 0 : 1; column = pad ? 1 : 0
        visible = true
        forceActiveFocus()
        // Finding the signs takes a moment the first time, so not at the first letter.
        if (letters.sounds && knows) Qt.callLater(() => knows.signsFor("a"))
    }
    /// The first letter of a name is a capital, also after a wrong one was taken away.
    function rub() {
        if (settled) { text = settled.text; sound = settled.sound; settled = null; asLetters = true; look(); return }
        if (!held) takeUp()
        if (sound) { sound = sound.slice(0, -1); look(); return }
        forget()
        text = Letters.rub(text)
        if (startsLarge()) upper = true
        suggest()
    }
    /// Where the letters have capitals at all.
    function startsLarge() { return capital && !whole && !!letters.shift && !letters.up && !letters.sticks }
    /// Puts the first row back.
    function forget() {
        const here = row === 0 && choices.length
        choices = []; into = []; choicesFrom = 0; held = false
        if (here) { row = cameFromRow; column = cameFrom }
    }
    function offer(some, isHeld, texts) {
        if (!choices.length || row !== 0) { cameFrom = column; cameFromRow = row }
        into = texts || []; choices = some; choicesFrom = 0; held = isHeld
    }
    // A row can get shorter under the remote.
    onKeysChanged: {
        if (row >= keys.length) row = keys.length - 1
        if (column >= keys[row].length) column = keys[row].length - 1
    }
    /// The Chinese signs for what is typed.
    function look() {
        const found = sound && knows && letters.sounds && !marks ? knows.signsFor(sound) : null
        if (found && found.signs.length) { offer(found.signs, false); taken = found.letters }
        else forget()
    }
    /// The words that may be meant take the place of the digits. Only there: in Hindi and Japanese the first row has letters.
    function suggest() {
        if (!likely || marks || sound || letters.sounds || !letters.rows[0].startsWith("1")) return
        const some = likely(text)
        if (some.length) offer(some.map(one => one.label), false, some.map(one => one.text))
        else if (into.length) forget()
    }
    /// For each choice, how many of the typed letters it stands for.
    property var taken: []
    function pick(at) {
        settled = null; asLetters = false
        if (held) { text = text.slice(0, -1) + choices[at]; forget(); suggest(); return }
        // Most look for one thing, so what comes next is the key that looks for it.
        if (into.length) { text = into[at]; forget(); row = keys.length - 1; column = keys[row].length - 1; return }
        text += choices[at]
        sound = sound.slice(taken[at])
        look()
        if (row === 0) column = 0
    }
    /// OK stays down on a letter that was just typed.
    function hold() {
        const some = Letters.like(lastTyped, knows ? knows.keyboard : "")
        if (pad || !some.length || sound || !text.endsWith(lastTyped)) return
        offer(some, true)
        row = column = 0
    }
    property string lastTyped
    Timer { id: holding; interval: 500; onTriggered: board.hold() }
    function hide() { visible = false; text = sound = ""; holding.stop(); forget(); if (from) from.forceActiveFocus() }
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
        if (settle()) return
        early = whole.length < least
        if (early) return
        const typed = whole, then = done
        hide()
        then(typed)
    }
    /// What was typed by its sound becomes the words it is, as on a phone. They are only shown: it may have been a Latin name, "women" or "panda". Another OK
    /// takes them, and Delete brings the letters back, which then stay. Says whether there is something new to see.
    function settle() {
        if (!sound || secret || address || asLetters || !knows || !letters.sounds || marks || /[A-Za-z.]$/.test(text)) return false
        const words = knows.wholeWords(sound)
        if (!words) return false
        settled = { text: text, sound: sound }
        text += words
        sound = ""
        forget()
        return true
    }
    /// What stood there before that, until something else is typed.
    property var settled: null
    property bool asLetters: false
    /// Whether nothing was typed yet behind what stood there from the start.
    property bool old: false
    /// The letters at its end are a sound again, so that a search can be changed and still get its words.
    function takeUp() {
        if (!old || sound || secret || address || !knows || !letters.sounds || marks) return
        const end = text.match(/[a-z']+$/)
        if (end && !/[A-Za-z.]$/.test(text.slice(0, end.index)) && knows.isSounds(end[0])) { text = text.slice(0, end.index); sound = end[0] }
    }
    /// A letter, from a key on the screen or a real one.
    function put(letter) {
        if (held) forget()
        const stay = asLetters && letter === " "
        settled = null; asLetters = false
        if (!pad && letters.sounds && !marks && /^[a-z']$/.test(letter)) { takeUp(); sound += letter; look() }
        else if (sound && letter === " " && choices.length && !stay) pick(0)
        else {
            if (sound) { text += sound; sound = ""; forget() }
            old = false
            text = letters.joins && !marks ? Letters.join(text, letter) : text + letter
            if (into.length && marks) forget()
            suggest()
        }
    }
    function hit(key) {
        if (key.picks) { pick(key.at); return }
        if (key.does === "more") { const next = choicesFrom + shownFrom(choicesFrom).length; choicesFrom = next < choices.length ? next : 0; column = 0; return }
        if (key.types) {
            lastTyped = key.types
            put(key.types)
            if (upper && !letters.sticks) upper = false
            return
        }
        else if (key.does === "shift") upper = !upper
        else if (key.does === "marks" || key.does === "page") {
            forget()
            if (key.does === "marks") marks = !marks
            else { page = (page + 1) % pages.length; upper = startsLarge() }
            // Still on the same key, though the rows have changed.
            row = keys.length - 1
            column = Math.max(0, keys[row].findIndex(one => one.does === key.does))
            look()
            suggest()
        }
        else if (key.does === "see") seen = !seen
        else if (key.does === "delete") rub()
        else finish()
    }
    Keys.onPressed: event => keyDown(event)
    function keyDown(event) {
        event.accepted = true
        const last = keys[row].length - 1, ok = [Qt.Key_Return, Qt.Key_Enter, Qt.Key_Select].includes(event.key)
        if (event.key === Qt.Key_Left) column = column ? column - 1 : last
        else if (event.key === Qt.Key_Right) column = column < last ? column + 1 : 0
        else if (event.key === Qt.Key_Up) vertical(-1)
        else if (event.key === Qt.Key_Down) { if (held) forget(); else vertical(1) }
        else if (event.key === Qt.Key_Menu) seen = !seen
        else if (event.key === Qt.Key_Backspace) { rub(); toDone() }
        else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) { if (held) forget(); else leave() }
        else if (ok) {
            const key = keys[row][column]
            if (!event.isAutoRepeat) { hit(key); if (key.types && key.types !== " ") holding.restart() }
            else if (key.does === "delete") rub()
        }
        else if (event.text && event.text >= " " && (!pad || /^[0-9]$/.test(event.text))) {
            put(event.text)
            // With number keys nobody looks at the arrows, and OK is next. Pressed too early, it does nothing.
            if (pad) { row = 3; column = 2 }
            else toDone()
        }
    }
    /// On a real keyboard Enter comes next. With Chinese typed by its sound it first shows the words.
    function toDone() { if (leads) { row = keys.length - 1; column = keys[row].length - 1 } }

    Keys.onReleased: event => { if (!event.isAutoRepeat) holding.stop() }

    Rectangle { anchors.fill: parent; color: "#e605070b" }
    /// What has to stay free at the upper edge, for the small second picture.
    property real spared: 0
    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.max(board.spared, (board.height - height * scale) / 2)
        transformOrigin: Item.Top
        // At the largest size it would be higher than the screen.
        scale: Math.min(1, ((board.spared ? 0.97 : 0.94) * board.height - board.spared) / height, 0.94 * board.width / width)
        spacing: 30 * Look.u
        Words { width: field.width; wrapMode: Text.Wrap; text: board.title; font { pixelSize: 40 * Look.u; weight: Font.Bold } }
        Words { visible: text !== ""; width: field.width; wrapMode: Text.Wrap; text: board.about; color: Look.dim; font.pixelSize: 26 * Look.u }
        Rectangle {
            id: field
            width: Math.max(grid.width, 760 * Look.u); height: 84 * Look.u; radius: 16 * Look.u
            color: Look.surface
            border { width: 2 * Look.u; color: Look.accent }
            Words {
                anchors { verticalCenter: parent.verticalCenter; left: parent.left; right: parent.right; margins: 28 * Look.u }
                text: (board.secret && !board.seen ? "•".repeat(board.whole.length) : board.whole) + "▏"
                font.pixelSize: 34 * Look.u
                elide: Text.ElideLeft
            }
        }
        Column {
            id: grid
            anchors.horizontalCenter: parent.horizontalCenter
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
                            readonly property bool off: modelData.does === "done" && board.whole.length < board.least
                            width: modelData.wide * board.step - 12 * Look.u
                            height: (board.pad ? 104 : 80) * Look.u
                            radius: 14 * Look.u
                            color: chosen ? Look.text : modelData.on ? Look.deepAccent : modelData.does === "done" && !off ? Look.deepAccent : "#262d3b"
                            opacity: off && !chosen ? 0.5 : 1
                            TapHandler {
                                function press() { board.row = line.index; board.column = key.index; board.hit(key.modelData) }
                                onTapped: press()
                                onLongPressed: { const types = !!key.modelData.types; press(); if (types) board.hold() }
                            }
                            Words {
                                visible: !key.modelData.sign
                                anchors.centerIn: parent
                                text: key.modelData.label || key.modelData.types || ""
                                color: key.chosen ? (key.off ? "#7a8090" : Look.onLight) : Look.text
                                font { pixelSize: (key.modelData.does || key.modelData.types === " " ? 26 : 32) * Look.u; weight: Font.Medium }
                            }
                            Sign { visible: !!key.modelData.sign; name: key.modelData.sign || ""; anchors.centerIn: parent; colour: key.chosen ? Look.onLight : Look.text }
                        }
                    }
                }
            }
        }
        Words {
            visible: !board.pad || board.secret
            width: field.width
            color: Look.dim
            font.pixelSize: 25 * Look.u
            wrapMode: Text.Wrap
            // Always there, so that nothing moves once enough is typed.
            readonly property bool few: board.least > 1 && board.whole.length < board.least
            opacity: few || !board.pad ? 1 : 0
            text: few ? board.atLeast
                : board.letters.sounds ? qsTr("Type the way it sounds, or only the first letters, then choose in the row at the top.")
                : board.letters.joins ? "" : qsTr("Hold OK on a letter for others like it.")
        }
    }
}
