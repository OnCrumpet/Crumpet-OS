// Stands in for the program's own Bluetooth, and remembers what was asked of it.
import QtQuick

QtObject {
    id: bluetooth
    property bool able: true
    property bool on: false
    property string busy: ""
    property var devices: []
    property bool looking: false
    property var asked: []
    property var trusted: []
    property var forgotten: []
    /// Forgetting takes a moment: only then is it gone from the list.
    property var leaving: []
    function gone() { const list = leaving; leaving = []; see(devices.filter(one => !list.includes(one.id))) }
    signal changed
    signal asks(string kind, string name, string code)
    signal couldNotConnect(string name, string why)

    function reset() { able = true; on = looking = false; busy = ""; devices = []; asked = []; trusted = []; forgotten = []; leaving = [] }
    function see(list) { devices = list; changed() }
    function fail() { busy = ""; changed(); couldNotConnect("", "It did not answer.") }

    function turn(now) { on = now }
    function look(now) { looking = now }
    // Whoever lets it trust at once has not read why it must not.
    function connectTo(id, trust) { if (trust !== false) trusted = trusted.concat(id); busy = id; asked = asked.concat(id) }
    function trust(id) { trusted = trusted.concat(id); see(devices.map(one => one.id === id ? Object.assign({}, one, { trusted: true }) : one)) }
    function forget(id) { if (busy === id) busy = ""; forgotten = forgotten.concat(id); leaving = leaving.concat(id) }
    function giveUp() { busy = "" }
    function answer(text) {}
}
