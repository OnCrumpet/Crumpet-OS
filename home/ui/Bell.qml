// How timers and alarms are put into words.
import QtQuick

QtObject {
    /// With the digits of the language.
    function digits(n) { return Number(n).toLocaleString(Qt.locale(), "f", 0) }
    function two(n) { return n < 10 ? digits(0) + digits(n) : digits(n) }
    /// "4:05", or "1:04:05" from an hour on.
    function left(ms) {
        const all = Math.ceil(Math.max(0, ms) / 1000), h = Math.floor(all / 3600), m = Math.floor(all / 60) % 60
        return h ? digits(h) + ":" + two(m) + ":" + two(all % 60) : digits(m) + ":" + two(all % 60)
    }
    function leftInWords(ms) { return qsTr("%1 left").arg(lasts(Math.max(60, Math.ceil(ms / 60000) * 60))) }
    /// "10 min", "1 h 30 min". Short forms, as they need no plural in any language.
    function lasts(seconds) {
        const h = Math.floor(seconds / 3600), m = Math.round(seconds / 60) % 60
        return [h ? qsTr("%1 h").arg(digits(h)) : "", m || !h ? qsTr("%1 min").arg(digits(m)) : ""].filter(text => text).join(" ")
    }
    /// "Monday, Tuesday", "Every day". Without a day it rings once.
    function days(list) {
        const all = list.map(day => Number(day)), only = some => all.length === some.length && some.every(day => all.includes(day))
        if (!all.length) return qsTr("Once")
        if (all.length === 7) return qsTr("Every day")
        if (only([1, 2, 3, 4, 5])) return qsTr("%1 to %2").arg(name(1)).arg(name(5))
        return all.map(name).join(", ")
    }
    function name(day) { return Qt.locale().standaloneDayName(day % 7, Locale.LongFormat) }
}
