#include "choose.h"
#include <QHash>
#include <algorithm>

using namespace Qt::StringLiterals;

QStringList choose::zonesOf(const QString &zoneTab, const QString &country)
{
    QStringList most, zones;
    for (const QString &line : zoneTab.split(u'\n')) {
        const QStringList parts = line.split(u'\t');
        if (!line.startsWith(u'#') && parts.size() >= 3 && parts[0] == country)
            (parts.value(3).contains("most areas"_L1) ? most : zones) << parts[2].trimmed();
    }
    return most + zones;
}

QString choose::cityOf(const QString &zone)
{
    return zone.section(u'/', -1).replace(u'_', u' ');
}

choose::Keyboard choose::keyboardFor(const QString &language, const QString &country)
{
    static const auto both = u"grp:alt_shift_toggle"_s;
    static const QHash<QString, QString> notLatin = {{u"ar"_s, u"ara"_s}, {u"hi"_s, u"in"_s}, {u"ru"_s, u"ru"_s}};
    if (const auto second = notLatin.value(language); !second.isEmpty())
        return {u"us,"_s + second, both};
    if (language == "en"_L1)
        return {country == "GB"_L1 || country == "IE"_L1 ? u"gb"_s : u"us"_s, {}};
    if (language == "es"_L1)
        return {country == "ES"_L1 ? u"es"_s : country == "US"_L1 ? u"us"_s : u"latam"_s, {}};
    if (language == "fr"_L1 && country == "CA"_L1)
        return {u"ca"_s, {}};
    if (country == "BE"_L1 && (language == "fr"_L1 || language == "de"_L1))
        return {u"be"_s, {}};
    if (country == "CH"_L1)
        return {u"ch"_s, {}};
    if (language == "pt"_L1)
        return {country == "BR"_L1 ? u"br"_s : u"pt"_s, {}};
    // The letters come from an input method, on a keyboard with Latin ones.
    if (language == "zh"_L1)
        return {u"us"_s, {}};
    static const QHash<QString, QString> others = {{u"de"_s, u"de"_s}, {u"fr"_s, u"fr"_s}, {u"it"_s, u"it"_s}, {u"ja"_s, u"jp"_s}, {u"ko"_s, u"kr"_s}};
    return {others.value(language, u"us"_s), {}};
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
        if (here && !id.isEmpty() && id != "custom"_L1)
            layouts << Layout{id, line.trimmed().section(u' ', 1).trimmed()};
    }
    std::sort(layouts.begin(), layouts.end(), [](const Layout &a, const Layout &b) { return a.name.localeAwareCompare(b.name) < 0; });
    return layouts;
}
