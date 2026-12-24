// Reads aloud where the remote is, for who cannot see it. Each thing that can be chosen says so in
// two properties, and this one looks for them from the chosen thing outwards:
//   spoken       what it is, as a list: its name first, then its state and what is said about it
//   spokenTitle  on what is around it, one text or a list: a page, a row, a question. Read when one
//                comes to it, and when it changes.
//   spokenState  what becomes of what is pressed, one text or a list, such as "3 typed". When it
//                changes, only it is read, and not the key again: that could be a digit of a PIN.
// Of what is still the same, only what changed is read: "45%", not the whole line again.
import QtQuick

QtObject {
    id: reader
    /// The one that has the remote, or none while that is with an app.
    property var window: null
    /// The language of the texts, where it is not the device's.
    property string language: ""
    property bool on: aloud.on
    /// Nothing else is said meanwhile, as when a PIN is asked for.
    property bool busy: false
    /// Said once, before the next thing that is read.
    property string first: ""

    readonly property var now: {
        const around = [], state = []
        let what = null
        for (let one = on && window ? window.activeFocusItem : null; one; one = one.parent) {
            if (!what && one.spoken !== undefined) what = one.spoken
            if (one.spokenState) state.push(...[].concat(one.spokenState))
            if (one.spokenTitle) around.unshift(...[].concat(one.spokenTitle))
        }
        const texts = list => list.map(text => String(text || "").trim()).filter(text => text)
        return { around: texts(around), what: texts(what || []), state: texts(state) }
    }
    property var before: ({ around: [], what: [], state: [] })
    onNowChanged: soon.restart()
    onOnChanged: {
        before = { around: [], what: [], state: [] }
        notes = []; note = null; told = {}; talking = false
        soon.restart()
    }

    /// What to say after `before`, when it is `now`.
    function news(before, now) {
        // Seconds that are counted down are not news.
        const steady = text => text.replace(/([:：] ?)\d{1,2}$/, "$1")
        const known = before.around.map(steady)
        const around = now.around.filter(text => !known.includes(steady(text)))
        const same = !around.length && before.what.length && before.what[0] === now.what[0]
        return [...around, ...(same ? now.what.filter(text => !before.what.includes(text)) : now.what),
            ...(now.state || []).filter(text => around.length || !(before.state || []).includes(text))]
    }

    /// Something that has no place of its own, such as a note that comes and goes. It waits until
    /// nothing else is said, and is said again if a press cut it off. With an `id` it can change:
    /// how far something is, is not news each time.
    function tell(texts, id) {
        const text = join(texts.filter(text => text))
        if (!on || !text) return
        const what = { id: id, text: text }
        // With only the numbers changed it says how far it is, and need not say so all the time.
        const plain = text.replace(/[0-9\u0660-\u0669\u0966-\u096f]+/g, ""), last = id ? told[id] : null
        if (last && last.plain === plain && Date.now() - last.at < quiet) {
            notes = notes.map(one => one.id === id ? what : one)
            // Should a press cut it off, the newer one is said.
            if (note && note.id === id) note = what
            return
        }
        if (id) told[id] = { plain: plain, at: Date.now() }
        notes = [...notes.filter(one => !id || one.id !== id), what].slice(-5)
        more()
    }
    property var notes: []
    property var note: null
    property int quiet: 60000
    /// What was said of each, without its numbers, and when.
    property var told: ({})
    property bool talking: false
    onBusyChanged: more()
    function more() {
        if (talking || busy || soon.running || !notes.length) return
        note = notes[0]
        notes = notes.slice(1)
        talking = true
        aloud.say(note.text, language)
    }
    readonly property Connections end: Connections {
        target: aloud
        function onSaid() { reader.talking = false; reader.note = null; reader.more() }
    }
    /// The voice makes a pause at a full stop.
    function join(texts) { return texts.map(text => /[.!?:;…。？！：؟।]$/.test(text) ? text : text + ".").join("\n") }

    // A move changes several things one after the other, and one that is passed on the way need not
    // be started.
    readonly property Timer soon: Timer {
        interval: 120
        onTriggered: {
            const said = reader.news(reader.before, reader.now)
            reader.before = reader.now
            if (!said.length || !reader.on) return reader.more()
            // Not when there is something newer of it.
            if (reader.note && !(reader.note.id && reader.notes.some(one => one.id === reader.note.id))) reader.notes = [reader.note, ...reader.notes]
            reader.note = null
            reader.talking = true
            if (reader.first) said.unshift(reader.first)
            reader.first = ""
            aloud.say(reader.join(said), reader.language)
        }
    }
}
