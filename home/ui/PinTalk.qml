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
    /// The page belongs to this now. Nothing else may ask on it, or one PIN would be typed for the other.
    property bool busy: false
    property var again: null           // asks for the old PIN once more, when it was wrong
    signal kept()
    signal left()
    signal failed(string why)

    function set() { fresh("", "") }
    function change(trouble) { ask(now, "", trouble, old => { again = change; fresh(old, "") }) }
    function takeAway(trouble) { ask(off, "", trouble, old => { again = takeAway; pin.choose("", old) }) }

    function fresh(old, trouble) {
        ask(choose, about, trouble, first => ask(qsTr("The same PIN again"), "", "", second => {
            if (first === second) pin.choose(first, old); else fresh(old, qsTr("Those two were not the same."))
        }))
    }
    function ask(title, text, trouble, does) {
        if (!busy) { again = null; page.leave() }
        busy = true
        page.ask({ title: title, text: text, trouble: trouble || "", does: does, leaves: () => { busy = false; left() } })
    }
    property Connections answers: Connections {
        target: talk.pin
        function onChosen(trouble, wrong) {
            // Whoever typed it has left meanwhile.
            if (!talk.busy) { if (!trouble) talk.kept(); return }
            if (wrong && talk.again) { talk.again(trouble); return }
            talk.busy = false
            talk.page.done()
            if (trouble) talk.failed(trouble); else talk.kept()
        }
    }
}
