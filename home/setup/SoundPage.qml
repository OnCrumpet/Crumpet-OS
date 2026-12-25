// Where the sound comes out, on a TV with more than one way for it: many small computers have a plug
// for headphones and one for the TV, and start with the wrong one. Whoever chooses one hears it. With
// only one way out there is nothing to choose, and the page does not come.
import QtQuick

QtObject {
    id: page
    property bool on: false
    /// None on the other editions, whose desktops show this themselves.
    property var sound: null
    property var trial: null
    /// Says what was chosen, and the notes wait for it.
    property var narrator: null
    readonly property bool needed: !!sound && sound.outputs.length > 1
    readonly property string heading: qsTr("Where should the sound come out?")
    readonly property string about: qsTr("Choose one to hear three notes from it. If you hear nothing, try the next one.")
    signal finished

    function lines() {
        const last = { label: qsTr("Continue"), sign: "check", run: () => page.finished() }
        return [last, ...(sound ? sound.outputs : []).map(one => ({ kind: "choice", label: one.name, about: one.own || "", value: one.used, run: () => sound.use(one.id) })), last]
    }

    /// What is to be heard next.
    property string output: ""
    onOnChanged: { output = ""; if (trial) trial.stop() }
    readonly property Connections there: Connections {
        target: page.sound
        function onMoved(output) {
            if (!page.on) return
            page.output = output
            page.soon.restart()
        }
    }
    // The voice begins a moment after something changed on the screen.
    readonly property Timer soon: Timer {
        interval: page.narrator && page.narrator.on ? 400 : 1
        onTriggered: {
            if (!page.output || page.narrator && page.narrator.talking) return
            page.trial.play(page.output)
            page.output = ""
        }
    }
    readonly property Connections voice: Connections {
        target: page.narrator
        function onTalkingChanged() { if (page.narrator.talking) page.trial?.stop(); else if (page.output) page.soon.restart() }
    }
}
