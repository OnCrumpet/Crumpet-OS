// The words, the time and the date in the phone's language. KDE's screen locker starts this, so the
// home screen's translations are not here, and its own start may be older than the chosen language.
pragma Singleton
import QtQuick
import QtCore
import "Texts.js" as Texts

QtObject {
    id: say
    readonly property Settings device: Settings { location: "file:///etc/locale.conf" }
    readonly property Settings home: Settings { location: StandardPaths.writableLocation(StandardPaths.GenericConfigLocation) + "/crumpet-home/settings.conf" }

    readonly property var locale: {
        const name = String(device.value("LANG", "") || Qt.locale().name).split(".")[0]
        return Qt.locale(/^(C|POSIX)?$/.test(name) ? "en" : name)
    }
    readonly property var words: Texts.all[locale.name.split("_")[0]] || ({})
    function it(text) { return words[text] || text }

    // As the home screen has them (home/src/device.cpp, decide.cpp).
    readonly property string clock: {
        const usual = locale.timeFormat(Locale.ShortFormat), half = /AP/i.test(usual)
        const wanted = String(home.value("half-days", half)) === "true"
        return wanted === half ? usual : wanted ? "h:mm AP" : "HH:mm"
    }
    readonly property string day: locale.dateFormat(Locale.LongFormat)
        .replace(/^y+\s*('[^']*'|[年년])?[\s,/.-]*/, "").replace(/[\s,،]*('[^']*'\s*)?y+(\s*'[^']*'\.?)?$/, "")
    // Large digits, without "AM". Taken out of the finished text: without it, Qt counts to 24.
    function time(now) { return now.toLocaleTimeString(locale, clock).replace(/\s*[AaPp]\.?\s?[Mm]\.?$/, "").replace(locale.amText, "").replace(locale.pmText, "").trim() }
    function date(now) { return now.toLocaleDateString(locale, day) }
}
