// Someone who cannot see the first page hears nothing of it either. So when nobody has pressed
// anything for a while, a voice says once, in every language, how to have the screen read aloud:
// Back three times, as on an Apple TV, or Escape on a computer. That works at any time on this page.
// Any press silences the voice, and does what it does otherwise: who sees the page has chosen
// something, and pressed twice when the first one was only for the voice. Who does not see it can
// still press Back three times, also from the page after this one.
import QtQuick

QtObject {
    id: offer
    /// The first page is open, on an edition that goes on reading after the setup.
    property bool on: false
    property bool touched: false
    /// { id, offer } of each language, in the order to say them.
    property var languages: []
    /// Said before, each time: how to pair a remote. Empty where there is no need.
    property var before: one => ""
    property int turn: -1
    signal wanted

    property int backs: 0
    readonly property Timer forget: Timer { interval: 2500; onTriggered: offer.backs = 0 }
    function back() {
        forget.restart()
        if (++backs < 3 || !on) return
        backs = 0
        wanted()
    }

    readonly property bool talking: turn >= 0

    onTouchedChanged: { if (talking && touched) aloud.offered = true; stop() }
    onOnChanged: if (!on) stop()
    function stop() { if (turn >= 0) { turn = -1; aloud.hush() } }
    function next() {
        turn++
        if (turn >= languages.length) { turn = -1; return }
        const one = languages[turn]
        if (!aloud.speaks(one.id)) return next()
        aloud.say([before(one), one.offer].filter(text => text).join("\n"), one.id)
    }
    readonly property Timer wait: Timer { interval: 20000; running: offer.on && !offer.touched && !aloud.on && !aloud.offered && aloud.able; onTriggered: offer.next() }
    readonly property Timer pause: Timer { interval: 900; onTriggered: if (offer.turn >= 0) offer.next() }
    readonly property Connections said: Connections { target: aloud; function onSaid() { if (offer.turn >= 0) offer.pause.restart() } }
}
