// Reads aloud where the remote is, for who cannot see it. Each thing that can be chosen says so in
// two properties, and this one looks for them from the chosen thing outwards:
//   spoken       what it is, as a list: its name first, then its state and what is said about it
//   spokenTitle  on what is around it, one text or a list: a page, a row, a question. Read when one
//                comes to it, and when it changes.
// Of what is still the same, only what changed is read: "45%", not the whole line again.
import QtQuick

QtObject {
    id: reader
    /// The one that has the remote, or none while that is with an app.
    property var window: null
    /// The language of the texts, where it is not the device's.
    property string language: ""
    property bool on: aloud.on
    /// Said once, before the next thing that is read.
    property string first: ""

    readonly property var now: {
        const around = []
        let what = null
        for (let one = on && window ? window.activeFocusItem : null; one; one = one.parent) {
            if (!what && one.spoken !== undefined) what = one.spoken
            if (one.spokenTitle) around.unshift(...[].concat(one.spokenTitle))
        }
        const texts = list => list.map(text => String(text || "").trim()).filter(text => text)
        return { around: texts(around), what: texts(what || []) }
    }
    property var before: ({ around: [], what: [] })
    onNowChanged: soon.restart()
    onOnChanged: { before = { around: [], what: [] }; soon.restart() }

    /// What to say after `before`, when it is `now`.
    function news(before, now) {
        // Seconds that are counted down are not news.
        const steady = text => text.replace(/([:：] ?)\d{1,2}$/, "$1")
        const known = before.around.map(steady)
        const around = now.around.filter(text => !known.includes(steady(text)))
        const same = !around.length && before.what.length && before.what[0] === now.what[0]
        return [...around, ...(same ? now.what.filter(text => !before.what.includes(text)) : now.what)]
    }
    /// Something that has no place of its own, such as a note that comes and goes. It waits for nothing.
    function tell(texts) { if (on) aloud.say(join(texts.filter(text => text)), language) }
    /// The voice makes a pause at a full stop.
    function join(texts) { return texts.map(text => /[.!?:;…。？！：؟।]$/.test(text) ? text : text + ".").join("\n") }

    // A move changes several things one after the other, and one that is passed on the way need not
    // be started.
    readonly property Timer soon: Timer {
        interval: 120
        onTriggered: {
            const said = reader.news(reader.before, reader.now)
            reader.before = reader.now
            if (!said.length || !reader.on) return
            if (reader.first) said.unshift(reader.first)
            reader.first = ""
            aloud.say(reader.join(said), reader.language)
        }
    }
}
