// Words about a child and their time, the same on every page.
pragma Singleton
import QtQuick

QtObject {
    readonly property var pictures: [["fox", qsTr("Fox")], ["cat", qsTr("Cat")], ["bear", qsTr("Bear")], ["rabbit", qsTr("Rabbit")],
                                     ["owl", qsTr("Owl")], ["frog", qsTr("Frog")], ["penguin", qsTr("Penguin")], ["fish", qsTr("Fish")]]
    /// Of seconds that are left, or null.
    function lasts(seconds) {
        if (seconds === null || seconds === undefined) return qsTr("No limit")
        return minutes(Math.ceil(seconds / 60))
    }
    function minutes(all) {
        const hours = Math.floor(all / 60), rest = all % 60
        return !hours ? qsTr("%1 min").arg(rest) : !rest ? qsTr("%1 h").arg(hours) : qsTr("%1 h %2 min").arg(hours).arg(rest)
    }
    /// "07:00" as this person writes it.
    function clock(text) {
        if (!text) return ""
        const [h, m] = text.split(":").map(Number)
        const usual = Qt.locale().timeFormat(Locale.ShortFormat), half = device.halfDays
        return new Date(2000, 0, 1, h, m).toLocaleTimeString(Qt.locale(), /ap/i.test(usual) === half ? usual : half ? "h:mm AP" : "HH:mm")
    }
    /// The day of the week, 1 for Monday, as everywhere in the service.
    function day(number) { return Qt.locale().standaloneDayName(number % 7, Locale.LongFormat) }
    function again(child) {
        const next = child.again
        if (!next) return ""
        // "7:00 a.m." ends in a dot already, where it is written so.
        const once = text => text.replace("..", ".")
        const at = clock(next.from)
        if (next.days === 0) return once(qsTr("It opens at %1.").arg(at))
        if (next.days === 1) return at ? once(qsTr("It opens again tomorrow at %1.").arg(at)) : qsTr("It opens again tomorrow.")
        const then = new Date(); then.setDate(then.getDate() + next.days)
        const name = day(then.getDay() || 7)
        return at ? once(qsTr("It opens again on %1 at %2.").arg(name).arg(at)) : qsTr("It opens again on %1.").arg(name)
    }
    /// What a grown-up should know of an app before this child gets it, or keeps it.
    function about(app, child) {
        const others = family.children.filter(c => c.id !== child.id && c.apps.includes(app.id)).map(c => c.name)
        const shared = others.length ? qsTr("%1 can open it too. A game may keep one player for all of them.").arg(Qt.locale().createSeparatedList(others)) : ""
        return [known(app), shared].filter(text => text).map(text => /[.!?。।؟]$/.test(text) || !shared ? text : text + ".").join(" ")
    }
    function known(app) {
        if (app.id === "io.github.oncrumpet.browser") return qsTr("It is the browser you use yourself, with your sign-ins, and opens any website. The parental lock in its own settings can keep it to the sites on its first page.")
        if (app.id === "io.github.oncrumpet.photos") return qsTr("It shows every photo and video on this device and on USB sticks.")
        return app.about || ""
    }
}
