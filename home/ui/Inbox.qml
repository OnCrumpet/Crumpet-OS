// Keeps what apps say until somebody has read it, and decides whether it is also shown at once.
import QtQuick
import "inbox.mjs" as Letters

QtObject {
    id: inbox
    property string when: "film"       // as Device.messages
    property bool film: false
    property var list: []
    readonly property int unseen: list.filter(one => !one.seen).length
    readonly property var missed: list.filter(one => one.missed)

    /// Keeps it. True if it is to be shown now.
    function take(what) {
        const shown = Letters.shows(what, when, film)
        list = Letters.add(list, what, Date.now(), !shown && when !== "never", !shown)
        return shown
    }
    function withdraw(id) { if (list.some(one => one.id === id)) list = Letters.without(list, id) }
    function clear() { list = [] }
    /// The list is on the screen.
    function see() { if (unseen || missed.length) list = Letters.seen(list) }
    /// A film begins. Which of those that are on the screen, or were to come next, wait until it is over.
    function hold(notes) {
        const waiting = when === "film" && film ? notes.filter(one => one.id && Letters.waits(one)) : []
        if (waiting.length) list = Letters.missed(list, waiting.map(one => one.id))
        return waiting
    }
    function tell() { list = Letters.told(list) }
}
