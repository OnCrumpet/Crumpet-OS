#include "choose.h"
#include <QHash>
#include <QSet>
#include <algorithm>
#include <memory>
#include <unicode/locid.h>
#include <unicode/tznames.h>

using namespace Qt::StringLiterals;

QStringList choose::zonesOf(const QString &zoneTab, const QString &country)
{
    QStringList most, zones;
    for (const QString &line : zoneTab.split(u'\n')) {
        const QStringList parts = line.split(u'\t');
        if (!line.startsWith(u'#') && parts.size() >= 3 && parts[0] == country)
            (parts.value(3).contains("most areas"_L1) ? most : zones) << parts[2].trimmed();
    }
    // Where that alone would offer a small town for a large one with the same time.
    static const QHash<QString, QStringList> large = {
        {u"AU"_s, {u"Australia/Sydney"_s, u"Australia/Melbourne"_s, u"Australia/Adelaide"_s}},
        {u"BR"_s, {u"America/Sao_Paulo"_s, u"America/Manaus"_s}},
        {u"CA"_s, {u"America/Toronto"_s, u"America/Vancouver"_s, u"America/Edmonton"_s, u"America/Winnipeg"_s}},
        {u"MX"_s, {u"America/Mexico_City"_s}},
        {u"RU"_s, {u"Europe/Moscow"_s, u"Europe/Samara"_s, u"Asia/Novosibirsk"_s}},
        {u"UA"_s, {u"Europe/Kyiv"_s}},
    };
    QStringList all;
    for (const QStringList &some : {large.value(country), most, zones})
        for (const QString &zone : some)
            if ((most.contains(zone) || zones.contains(zone)) && !all.contains(zone))
                all << zone;
    return all;
}

QString choose::cityOf(const QString &zone, const QString &language)
{
    // Qt names zones, but not their cities. ICU, which Qt itself uses, does.
    UErrorCode error = U_ZERO_ERROR;
    const std::unique_ptr<icu::TimeZoneNames> names(icu::TimeZoneNames::createInstance(icu::Locale(language.toLatin1().constData()), error));
    if (U_SUCCESS(error) && names) {
        icu::UnicodeString city;
        names->getExemplarLocationName(icu::UnicodeString(zone.utf16(), int32_t(zone.size())), city);
        if (!city.isBogus() && !city.isEmpty())
            // "Knox, Indiana": with others beside it, the state would read as a city too.
            return QString::fromUtf16(city.getBuffer(), city.length()).section(u',', 0, 0);
    }
    return zone.section(u'/', -1).replace(u'_', u' ');
}

choose::Keyboard choose::keyboardFor(const QString &language, const QString &country)
{
    static const QHash<QString, QString> notLatin = {{u"ar"_s, u"ara"_s}, {u"hi"_s, u"in"_s}, {u"ru"_s, u"ru"_s}};
    if (const auto second = notLatin.value(language); !second.isEmpty())
        return withLatin(second);
    if (language == "en"_L1)
        return {country == "GB"_L1 || country == "IE"_L1 ? u"gb"_s : u"us"_s, {}};
    if (language == "es"_L1)
        return {country == "ES"_L1 ? u"es"_s : country == "US"_L1 ? u"us"_s : u"latam"_s, {}};
    if (language == "fr"_L1 && country == "CA"_L1)
        return {u"ca"_s, {}};
    if (country == "BE"_L1 && (language == "fr"_L1 || language == "de"_L1))
        return {u"be"_s, {}};
    if (country == "CH"_L1)
        return {language == "fr"_L1 ? u"ch(fr)"_s : u"ch"_s, {}};
    if (language == "pt"_L1)
        return {country == "BR"_L1 ? u"br"_s : u"pt"_s, {}};
    // The letters come from an input method, on a keyboard with Latin ones.
    if (language == "zh"_L1)
        return {u"us"_s, {}};
    static const QHash<QString, QString> others = {{u"de"_s, u"de"_s}, {u"fr"_s, u"fr"_s}, {u"it"_s, u"it"_s}, {u"ja"_s, u"jp"_s}, {u"ko"_s, u"kr"_s}};
    return {others.value(language, u"us"_s), {}};
}

choose::Keyboard choose::withLatin(const QString &layout)
{
    // Those whose letters are others. Their Latin ones, if any, are under other names in XKB.
    static const QSet<QString> notLatin = {
        u"af"_s, u"am"_s, u"ara"_s, u"bd"_s, u"bg"_s, u"bt"_s, u"by"_s, u"eg"_s, u"et"_s, u"ge"_s, u"gn"_s, u"gr"_s, u"il"_s,
        u"in"_s, u"iq"_s, u"ir"_s, u"kg"_s, u"kh"_s, u"kz"_s, u"la"_s, u"lk"_s, u"ma"_s, u"mk"_s, u"mm"_s, u"mn"_s, u"mv"_s,
        u"my"_s, u"np"_s, u"pk"_s, u"rs"_s, u"ru"_s, u"sy"_s, u"th"_s, u"tj"_s, u"ua"_s, u"uz"_s};
    if (!notLatin.contains(layout))
        return {layout, {}};
    return {u"us,"_s + layout, u"grp:alt_shift_toggle"_s};
}

std::pair<QString, QString> choose::apart(const QString &layouts)
{
    QStringList names, variants;
    for (const QString &one : layouts.split(u',')) {
        names << one.section(u'(', 0, 0);
        variants << one.section(u'(', 1).chopped(one.contains(u'(') ? 1 : 0);
    }
    return {names.join(u','), variants.join(u',')};
}

QString choose::together(const QString &layouts, const QString &variants)
{
    const QStringList with = variants.split(u',');
    QStringList all = layouts.split(u',');
    for (int i = 0; i < all.size(); ++i)
        if (!with.value(i).isEmpty())
            all[i] += u'(' + with[i] + u')';
    return all.join(u',');
}

QList<choose::Layout> choose::layoutsIn(const QString &baseList)
{
    QList<Layout> layouts;
    bool here = false;
    for (const QString &line : baseList.split(u'\n')) {
        if (line.startsWith(u'!')) {
            here = line.mid(1).trimmed() == "layout"_L1;
            continue;
        }
        const QString id = line.trimmed().section(u' ', 0, 0);
        // The one variant that is what is printed on the keyboards of a million people.
        if (id == "fr"_L1 && line.trimmed().section(u' ', 1).trimmed().startsWith("ch: "_L1))
            layouts << Layout{u"ch(fr)"_s, line.section(u"ch: "_s, 1).trimmed()};
        if (here && !id.isEmpty() && id != "custom"_L1)
            layouts << Layout{id, line.trimmed().section(u' ', 1).trimmed()};
    }
    std::sort(layouts.begin(), layouts.end(), [](const Layout &a, const Layout &b) { return a.name.localeAwareCompare(b.name) < 0; });
    return layouts;
}
