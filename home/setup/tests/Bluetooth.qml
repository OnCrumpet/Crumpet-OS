// Stands in for the program's own Bluetooth.
import QtQuick

QtObject {
    property bool able: true
    property bool on: false
    property string busy: ""
    property var devices: []
    signal changed
    signal asks(string kind, string name, string code)
    signal couldNotConnect(string name, string why)

    function reset() { able = true; on = false; busy = ""; devices = answers = [] }
    function turn(now) { on = now }
    function look(now) {}
    function giveUp() { busy = "" }
    property var answers: []
    function answer(text) { answers = [...answers, text] }
}
