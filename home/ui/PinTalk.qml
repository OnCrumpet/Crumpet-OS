// Chooses, changes or takes away a PIN, with the page of digits (PinPage.qml, on a phone PinPad.qml).
import QtQuick

QtObject {
    id: talk
    /// src/pin.h
    required property var pin
    required property var page
    property string choose: qsTr("Choose a PIN")
    property string about
    property string now: qsTr("Your PIN as it is now")
    property string off: qsTr("Your PIN, to turn it off")
    property string twice: qsTr("The same PIN again")
    property int least: 4              // digits of a new one
    property string also               // asks for a second one that is needed. Both are then the old one, a line each
    /// The page belongs to this now. Nothing else may ask on it, or one PIN would be typed for the other.
    property bool busy: false
    property bool waiting: false       // for the answer, also after whoever typed has left
    property var again: null           // asks for the old PIN once more, when it was wrong
    signal kept()
    signal left()
    signal failed(string why)

    function set() { fresh("", "") }
    function change(trouble) { ask(now, "", trouble, old => { again = change; if (also) ask(also, "", "", second => fresh(old + "\n" + second, "")); else fresh(old, "") }) }
    function takeAway(trouble) { ask(off, "", trouble, old => { again = takeAway; send("", old) }) }

    function fresh(old, trouble) {
        ask(choose, about, trouble, first => ask(twice, "", "", second => {
            if (first === second) send(first, old); else fresh(old, qsTr("Those two were not the same."))
        }, least), least)
    }
    function send(fresh, old) { waiting = true; pin.choose(fresh, old) }
    function ask(title, text, trouble, does, digits) {
        // The answer to the last one would be taken for the answer to this.
        if (waiting && !busy) return
        if (!busy) { again = null; page.leave() }
        busy = true
        page.ask({ title: title, text: text, trouble: trouble || "", does: does, least: digits || 4, leaves: () => { if (busy) { busy = false; left() } } })
    }
    property Connections answers: Connections {
        target: talk.pin
        function onChosen(trouble, wrong) {
            talk.waiting = false
            // Whoever typed it may have left meanwhile. A wrong one changed nothing then, as they wanted.
            if (wrong && (talk.again || !talk.busy)) { if (talk.busy) talk.again(trouble); return }
            if (talk.busy) { talk.busy = false; talk.page.done() }
            if (trouble) talk.failed(trouble); else talk.kept()
        }
    }
}
