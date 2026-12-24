#include "choose.h"
#include <QHash>
#include <QMap>
#include <algorithm>
#include <algorithm>
#include <memory>
#include <unicode/locid.h>
#include <unicode/tznames.h>
#include <unicode/translit.h>
#include <unicode/ucnv.h>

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

// What is typed here is mostly a name, so signs that many names have come first. Put together by
// hand from well-known family names, then given names, simplified and traditional.
static const auto inNames = QStringLiteral(
    "王李张張刘劉陈陳杨楊赵趙黄黃周吴吳徐孙孫胡朱高林何郭马馬罗羅梁宋郑鄭谢謝韩韓唐冯馮于董萧蕭程曹袁邓鄧许許傅沈曾彭吕呂苏蘇卢盧蒋蔣蔡贾賈丁魏薛叶葉阎閻余潘杜戴夏钟鍾汪田任姜范方石姚谭譚廖邹鄒熊金陆陸郝孔白崔康毛邱秦江史顾顧侯邵孟龙龍万萬段雷钱錢汤湯尹黎易常武乔喬贺賀赖賴龚龔文欧歐施洪游詹翁柯"
    "伟偉芳娜秀英敏静靜丽麗强強磊军軍洋勇艳艷杰傑娟涛濤明超兰蘭霞平刚剛桂玲华華红紅建国國辉輝力永健世广廣志义義兴興良海山仁波宁寧贵貴福生元全胜勝学學祥才发發成星光天达達安中美慧雅婷怡君雨欣梓涵浩宇轩軒佳思琪雪梅子晨诗詩嘉俊豪心悦悅晓曉春月云雲玉珍珠爱愛莉燕凤鳳琴素淑惠清新一小大家乐樂");

/// Every sign by its sound, those in daily use first. ICU knows how each is read, also in family
/// names, where some are read differently. Which ones are common comes from the order of two old
/// standards, which put the common signs in their first half.
static QMap<QString, QStringList> bySound(bool traditional)
{
    UErrorCode error = U_ZERO_ERROR;
    UConverter *standard = ucnv_open(traditional ? "Big5" : "GB2312", &error);
    if (U_FAILURE(error))
        return {};
    QString all;
    for (int one = traditional ? 0xa4 : 0xb0; one <= (traditional ? 0xf9 : 0xf7); ++one)
        for (int two = traditional ? 0x40 : 0xa1; two <= 0xfe; ++two) {
            const char bytes[] = {char(one), char(two)};
            UChar sign[2];
            error = U_ZERO_ERROR;
            const int length = ucnv_toUChars(standard, sign, 2, bytes, 2, &error);
            if (U_SUCCESS(error) && length == 1 && sign[0] >= 0x4e00 && sign[0] <= 0x9fff)
                all += QChar(sign[0]) + u'\n';
        }
    ucnv_close(standard);
    QMap<QString, QStringList> found;
    for (const char *way : {"Han-Latin", "Han-Latin/Names"}) {
        error = U_ZERO_ERROR;
        const std::unique_ptr<icu::Transliterator> reads(icu::Transliterator::createInstance(way, UTRANS_FORWARD, error));
        if (U_FAILURE(error) || !reads)
            continue;
        icu::UnicodeString text(all.utf16(), int32_t(all.size()));
        reads->transliterate(text);
        const QStringList sounds = QString::fromUtf16(text.getBuffer(), text.length()).split(u'\n');
        for (qsizetype i = 0; i < sounds.size() && i * 2 < all.size(); ++i) {
            QString plain;
            for (const QChar c : sounds[i].normalized(QString::NormalizationForm_D)) {
                if (c == QChar(0x308) && plain.endsWith(u'u'))
                    plain.back() = u'v';
                else if (c >= u'a' && c <= u'z')
                    plain += c;
            }
            QStringList &signs = found[plain];
            if (!plain.isEmpty() && !signs.contains(all[i * 2]))
                signs << all[i * 2];
        }
    }
    found.remove({});
    const auto place = [](const QString &sign) { const auto at = inNames.indexOf(sign); return at < 0 ? inNames.size() : at; };
    for (QStringList &signs : found)
        std::stable_sort(signs.begin(), signs.end(), [&](const QString &a, const QString &b) { return place(a) < place(b); });
    return found;
}

choose::Signs choose::signsFor(const QString &sound, bool traditional)
{
    // Made when first asked for, as it takes a moment.
    static QMap<QString, QStringList> both[2];
    auto &known = both[traditional];
    if (known.isEmpty())
        known = bySound(traditional);
    const QString typed = sound.toLower();
    // An apostrophe parts what could be read as one: "xi'an".
    const QString now = typed.section(u'\'', 0, 0);
    // The longest sound there is: "zhangwei" begins with "zhang".
    for (int length = qMin(6, int(now.size())); length > 0; --length)
        if (const auto signs = known.value(now.first(length)); !signs.isEmpty())
            return {length + (length == now.size() && typed.size() > length), signs};
    // The beginning of one.
    Signs begun{int(now.size()), {}};
    for (auto one = known.lowerBound(now); !now.isEmpty() && one != known.end() && one.key().startsWith(now) && begun.signs.size() < 60; ++one)
        begun.signs << one->first(qMin(6, one->size()));
    return begun;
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
