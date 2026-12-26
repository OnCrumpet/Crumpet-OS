#include "choose.h"
#include <QFile>
#include <QHash>
#include <QMap>
#include <QSaveFile>
#include <QSet>
#include <algorithm>
#include <climits>
#include <map>
#include <memory>
#include <QLocale>
#include <unicode/alphaindex.h>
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

/// So many of them are family names.
static const qsizetype familyNames = inNames.indexOf(u'柯') + 1;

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
    return found;
}

/// The words that home/chinese/make.py wrote: a line for each sound, how much it is used, and what is read so, in the order of the bytes. They stay
/// in the file, which the system keeps in memory only while there is room.
class Words
{
public:
    explicit Words(const QString &path) : m_file(path)
    {
        if (m_file.open(QIODevice::ReadOnly))
            if (const uchar *all = m_file.map(0, m_file.size()))
                m_all = QByteArrayView(all, m_file.size());
    }
    QStringList at(const QByteArray &sound) const
    {
        const qsizetype from = place(sound + ' ');
        const QByteArrayView found = line(from);
        return found.startsWith(sound + ' ') && found.size() > sound.size() + 3 ? QString::fromUtf8(found.sliced(sound.size() + 3)).split(u' ') : QStringList();
    }
    /// The first word of each longer sound that begins so, those used most first.
    QStringList longer(const QByteArray &begun, int most) const
    {
        QList<QByteArrayView> lines;
        for (qsizetype from = place(begun); from < m_all.size() && lines.size() < 2000;) {
            const QByteArrayView one = line(from);
            if (!one.startsWith(begun))
                break;
            if (one.size() > begun.size() && one[begun.size()] != ' ' && one.indexOf(' ') + 3 < one.size() && one.contains(' '))
                lines << one;
            from += one.size() + 1;
        }
        const auto used = [](QByteArrayView one) { return one[one.indexOf(' ') + 1]; };
        std::stable_sort(lines.begin(), lines.end(), [&](QByteArrayView a, QByteArrayView b) { return used(a) > used(b); });
        QStringList found;
        for (const QByteArrayView one : std::as_const(lines).first(qMin<qsizetype>(most, lines.size())))
            found << QString::fromUtf8(one).section(u' ', 2, 2);
        return found;
    }

private:
    QByteArrayView line(qsizetype from) const
    {
        const QByteArrayView rest = m_all.sliced(from);
        const qsizetype end = rest.indexOf('\n');
        return end < 0 ? rest : rest.first(end);
    }
    /// Where the first line begins that is not before this.
    qsizetype place(const QByteArray &key) const
    {
        qsizetype low = 0, high = m_all.size();
        while (low < high) {
            qsizetype middle = (low + high) / 2;
            while (middle > low && m_all[middle - 1] != '\n')
                --middle;
            const QByteArrayView one = line(middle);
            if (one.compare(key) < 0)
                low = middle + one.size() + 1;
            else
                high = middle;
        }
        return qMin(low, m_all.size());
    }
    QFile m_file;
    QByteArrayView m_all;
};

static const Words &wordsIn(const QString &folder, bool traditional)
{
    static std::map<QString, Words> files;
    const QString path = folder + (traditional ? "/hant.txt"_L1 : "/hans.txt"_L1);
    return files.try_emplace(path, path).first->second;
}

static const QMap<QString, QStringList> &signsBySound(const Words &file, const QString &words, bool traditional)
{
    // Made when first asked for, as it takes a moment.
    static QHash<QString, QMap<QString, QStringList>> all;
    auto &known = all[words + (traditional ? "/hant"_L1 : "/hans"_L1)];
    if (known.isEmpty()) {
        known = bySound(traditional);
        // "ü" is a "v" here, but before an "e" most write a "u".
        for (const auto &[usual, own] : {std::pair("lue"_L1, "lve"_L1), std::pair("nue"_L1, "nve"_L1)})
            known.insert(usual, known.value(own));
        // Those in daily use first, after the ones in names.
        const QString daily = file.at("3").join(QString());
        QHash<QChar, int> place;
        for (const QChar sign : inNames)
            place.insert(sign, place.size());
        for (const QChar sign : daily)
            if (!place.contains(sign))
                place.insert(sign, place.size());
        for (QStringList &signs : known)
            std::stable_sort(signs.begin(), signs.end(), [&](const QString &a, const QString &b) { return place.value(a[0], INT_MAX) < place.value(b[0], INT_MAX); });
    }
    return known;
}

choose::Signs choose::signsFor(const QString &sound, bool traditional, const QString &words)
{
    Signs offered;
    const QString typed = sound.toLower();
    if (typed.isEmpty())
        return offered;
    const Words &file = wordsIn(words, traditional);
    const auto &known = signsBySound(file, words, traditional);
    const auto offer = [&](const QStringList &some, qsizetype letters) {
        for (const QString &one : some)
            if (!offered.signs.contains(one)) {
                offered.signs << one;
                offered.letters << int(letters);
            }
    };
    // An apostrophe parts what could be read as one: "xi'an".
    const QString now = typed.section(u'\'', 0, 0);
    // The longest sound there is: "zhangwei" begins with "zhang".
    qsizetype first = qMin(qsizetype(6), now.size());
    while (first > 0 && !known.contains(now.first(first)))
        --first;

    QByteArray plain = QString(typed).remove(u'\'').toLatin1();
    const QByteArray written = plain;
    if ((typed.contains("lue"_L1) || typed.contains("nue"_L1)) && file.at(plain).isEmpty() && file.longer(plain, 1).isEmpty())
        plain.replace("lue", "lve").replace("nue", "nve");
    // One whole sound: its signs come before the words that could be read so, "lian" is 连 more often than 立案.
    const bool single = first > 0 && first == typed.size();
    const QStringList signs = first > 0 ? known.value(now.first(first)) : QStringList();
    if (single)
        offer(signs.mid(0, 3), first);
    // How many of the typed letters that many of the plain ones are.
    const auto lettersOf = [&](qsizetype size) {
        qsizetype all = 0;
        for (; all < typed.size() && (size > 0 || typed[all] == u'\''); ++all)
            size -= typed[all] != u'\'';
        return all;
    };
    offer(file.at(plain).mid(0, single ? 3 : -1), typed.size());
    // A name that is no word: a family name, and one or two signs that many given names have.
    if (first > 0 && !single) {
        QStringList names;
        const auto givenBy = [&](const QByteArray &sound) {
            QStringList some = file.at("2" + sound);
            std::stable_partition(some.begin(), some.end(), [](const QString &one) { return inNames.indexOf(one) >= familyNames; });
            return some;
        };
        for (qsizetype family = qMin(qsizetype(6), plain.size() - 1); family > 0 && names.isEmpty(); --family) {
            QStringList families;
            for (const QString &one : known.value(QString::fromLatin1(plain.first(family))))
                if (const auto at = inNames.indexOf(one); at >= 0 && at < familyNames && families.size() < 2)
                    families << one;
            if (families.isEmpty())
                continue;
            const QByteArray rest = plain.sliced(family);
            QStringList given = givenBy(rest).mid(0, 3);
            for (qsizetype one = 1; one < rest.size(); ++one)
                for (const QString &a : givenBy(rest.first(one)).mid(0, 2))
                    for (const QString &b : givenBy(rest.sliced(one)).mid(0, 2))
                        given << a + b;
            for (const QString &one : given.mid(0, 4))
                for (const QString &name : std::as_const(families))
                    names << name + one;
        }
        offer(names.mid(0, 6), typed.size());
    }
    offered.whole = !offered.signs.isEmpty();
    // Only the first letters of a word: "zg" for "zhongguo", and "nh" for "nihao", though 嗯 is read "n".
    const bool more = !single && first > 0;
    if (more && plain.size() < 3)
        offer(file.at("1" + plain), typed.size());
    // More than a sound, and not yet a word.
    if (plain.size() > first && first > 0)
        offer(file.longer(plain, 6), typed.size());
    if (more)
        offer(file.at("1" + plain), typed.size());
    // Words that it begins with.
    for (qsizetype size = plain.size() - 1; size > 1 && first > 0; --size) {
        if (size > first)
            offer(file.at(plain.first(size)).mid(0, 3), lettersOf(size));
        // "nuer" is 努尔 too.
        if (written != plain && written.first(size) != plain.first(size))
            offer(file.at(written.first(size)).mid(0, 3), lettersOf(size));
    }
    if (first > 0) {
        offer(signs, first + (first == now.size() && typed.size() > first));
        if (single)
            offer(file.at(plain) + file.at("1" + plain), typed.size());
        return offered;
    }
    // The beginning of a sound.
    QStringList begun;
    for (auto one = known.lowerBound(now); !now.isEmpty() && one != known.end() && one.key().startsWith(now) && begun.size() < 60; ++one)
        begun << one->first(qMin(6, one->size()));
    offer(begun, now.size());
    offer(file.at("1" + plain), typed.size());
    return offered;
}

/// Parts that together use up all of the letters, or none. The longest words are tried first: "deyinyue" is 的音乐, as nothing goes on after 得意.
/// `never` has how many letters were left where no way led on.
static QStringList partsOf(const QString &rest, bool traditional, const QString &words, QSet<qsizetype> &never)
{
    // Single signs can be made of nearly anything, "mario" too, so only these may stand between words: 我的音乐.
    static const QString between = QStringLiteral("我你他她的是在看听聽和有不要想");
    if (never.contains(rest.size()))
        return {};
    const choose::Signs found = choose::signsFor(rest, traditional, words);
    if (found.whole)
        return {found.signs.first()};
    for (const bool single : {false, true}) {
        int tried = 0;
        for (qsizetype i = 0; i < found.signs.size(); ++i) {
            const int letters = found.letters[i];
            if (letters >= rest.size() || letters == tried || (found.signs[i].size() == 1) != single || (single && !between.contains(found.signs[i])))
                continue;
            tried = letters;
            if (const QStringList more = partsOf(rest.sliced(letters), traditional, words, never); !more.isEmpty())
                return QStringList{found.signs[i]} + more;
        }
    }
    never.insert(rest.size());
    return {};
}

QString choose::wholeWords(const QString &sound, bool traditional, const QString &words)
{
    // Nobody types that much without choosing in between.
    if (sound.size() > 100)
        return {};
    QSet<qsizetype> never;
    const QStringList parts = partsOf(sound, traditional, words, never);
    // One sign may be all there is, but a row of single ones is no word.
    return parts.size() == 1 || std::any_of(parts.begin(), parts.end(), [](const QString &one) { return one.size() > 1; }) ? parts.join(QString()) : QString();
}

bool choose::isSounds(const QString &letters, bool traditional)
{
    const QString words = QStringLiteral("/usr/share/crumpet-home/chinese");
    const auto &known = signsBySound(wordsIn(words, traditional), words, traditional);
    // Up to where the letters can be read, in one way or another.
    QList<bool> read(letters.size() + 1, false);
    read[0] = true;
    for (qsizetype from = 0; from < letters.size(); ++from) {
        if (!read[from])
            continue;
        if (letters[from] == u'\'')
            read[from + 1] = true;
        const QString rest = letters.sliced(from);
        const auto next = known.lowerBound(rest);
        if (next != known.end() && next.key().startsWith(rest))
            return true;
        for (qsizetype size = 1; size <= qMin(qsizetype(6), rest.size()); ++size)
            if (known.contains(rest.first(size)))
                read[from + size] = true;
    }
    return read.last();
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

QStringList choose::keyboardsFor(const QString &language, const QString &country, const QString &used)
{
    // Where the keyboards in the shops have a print of their own. Elsewhere it is mostly the American one.
    static const QHash<QString, QString> sold = [] {
        QHash<QString, QString> all = {{u"AT"_s, u"de"_s}, {u"CA"_s, u"us"_s}, {u"CZ"_s, u"cz"_s}, {u"GB"_s, u"gb"_s}, {u"IE"_s, u"gb"_s}, {u"JP"_s, u"jp"_s},
            {u"KR"_s, u"kr"_s}, {u"LI"_s, u"ch"_s}, {u"US"_s, u"us"_s}};
        for (const auto &same : {u"al"_s, u"am"_s, u"az"_s, u"ba"_s, u"be"_s, u"bg"_s, u"br"_s, u"by"_s, u"ch"_s, u"cn"_s, u"de"_s, u"dk"_s, u"ee"_s, u"es"_s,
                 u"fi"_s, u"fo"_s, u"fr"_s, u"ge"_s, u"gr"_s, u"hr"_s, u"hu"_s, u"il"_s, u"ir"_s, u"is"_s, u"it"_s, u"kz"_s, u"lt"_s, u"lv"_s, u"me"_s,
                 u"mk"_s, u"no"_s, u"pl"_s, u"pt"_s, u"ro"_s, u"rs"_s, u"ru"_s, u"se"_s, u"si"_s, u"sk"_s, u"th"_s, u"tr"_s, u"tw"_s, u"ua"_s})
            all.insert(same.toUpper(), same);
        for (const auto &arabic : {u"AE"_s, u"BH"_s, u"EG"_s, u"IQ"_s, u"JO"_s, u"KW"_s, u"LB"_s, u"LY"_s, u"OM"_s, u"PS"_s, u"QA"_s, u"SA"_s, u"SD"_s, u"SY"_s, u"YE"_s})
            all.insert(arabic, u"ara"_s);
        for (const auto &spanish : {u"AR"_s, u"BO"_s, u"CL"_s, u"CO"_s, u"CR"_s, u"CU"_s, u"DO"_s, u"EC"_s, u"GT"_s, u"HN"_s, u"MX"_s, u"NI"_s, u"PA"_s, u"PE"_s,
                 u"PY"_s, u"SV"_s, u"UY"_s, u"VE"_s})
            all.insert(spanish, u"latam"_s);
        return all;
    }();
    const QString own = keyboardFor(language, country).layouts;
    // Two languages, two prints.
    const bool french = language == "fr"_L1 && (country == "CA"_L1 || country == "CH"_L1);
    QString first = french ? own : withLatin(sold.value(country, own)).layouts;
    // Bought there, and also for the letters of the person's own language.
    if (own.startsWith("us,"_L1) && !first.contains(u',') && first != "us"_L1)
        first += own.mid(2);
    else if (own.startsWith("us,"_L1) && first == "us"_L1)
        first = own;
    QStringList all{first};
    for (const QString &one : {own, u"us"_s})
        if (!all.contains(one))
            all << one;
    // The long list has no pairs but those with the American one.
    if (used.contains(u',') && !all.contains(used))
        all << used;
    return all;
}

QString choose::localeOf(const QString &language, const QString &country, const std::function<bool(const QString &)> &installed)
{
    const auto of = [&](const QString &land) { return language + u'_' + land + u".UTF-8"_s; };
    if (installed(of(country)))
        return of(country);
    const QLocale usual(language);
    // English is written nearly alike everywhere, so it can be that of a country where the clock
    // and the date are as here. In other languages that would change words, or even the letters.
    if (usual.language() == QLocale::English) {
        QLocale here(language + u'_' + country);
        if (QLocale::territoryToCode(here.territory()) != country)
            here = QLocale(QLocale::AnyLanguage, QLocale::codeToTerritory(country));
        const QString like = !here.timeFormat(QLocale::ShortFormat).contains(u"AP"_s, Qt::CaseInsensitive) ? u"IE"_s
            : here.dateFormat(QLocale::ShortFormat).startsWith(u'M') ? u"US"_s : u"AU"_s;
        if (installed(of(like)))
            return of(like);
    }
    // Where most people speak it.
    return of(QLocale::territoryToCode(usual.territory()));
}

QLocale choose::formatsOf(const QString &language, const QString &country, const std::function<bool(const QString &)> &installed)
{
    // Qt has more pairs than the C library, and gives another country's for those that it lacks.
    const QLocale own(language + u'_' + country);
    return QLocale::territoryToCode(own.territory()) == country ? own : QLocale(localeOf(language, country, installed).section(u'.', 0, 0));
}

QString choose::countryOf(const QString &locale, const QString &kept)
{
    if (const QStringList parts = kept.trimmed().split(u' '); parts.size() == 2 && parts[0].size() == 2 && parts[1] == locale)
        return parts[0];
    return locale.section(u'.', 0, 0).section(u'_', 1);
}

/// Where the device keeps what a person has set. Another one is for tests.
static QString settings()
{
    return qEnvironmentVariable("CRUMPET_SETTINGS", u"/var/lib/crumpet-os/settings"_s);
}

static QString contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QString choose::countryKept(const QString &locale)
{
    return countryOf(locale, contents(settings() + u"/setup/country"_s));
}

QString choose::keepCountry(const QString &country, const QString &locale)
{
    QSaveFile file(settings() + u"/setup/country"_s);
    if (file.open(QIODevice::WriteOnly) && file.write(u"%1 %2\n"_s.arg(country, locale).toUtf8()) > 0 && file.commit())
        return {};
    return file.errorString();
}

QString choose::countryHere()
{
    // This is what /etc/locale.conf leads to.
    for (const QString &line : contents(settings() + u"/locale.conf"_s).split(u'\n'))
        if (line.startsWith("LANG="_L1))
            return countryKept(line.mid(5).remove(u'"').trimmed());
    return {};
}

QStringList choose::initials(const QStringList &names, const QString &language)
{
    UErrorCode error = U_ZERO_ERROR;
    icu::AlphabeticIndex letters(icu::Locale(language.toLatin1().constData()), error);
    // Countries keep names of their own among the others.
    letters.addLabels(icu::Locale::getEnglish(), error);
    const std::unique_ptr<icu::AlphabeticIndex::ImmutableIndex> index(U_SUCCESS(error) ? letters.buildImmutableIndex(error) : nullptr);
    QStringList all;
    for (const QString &name : names) {
        const auto *bucket = index && U_SUCCESS(error) ? index->getBucket(index->getBucketIndex(icu::UnicodeString(name.utf16(), int32_t(name.size())), error)) : nullptr;
        if (!bucket || U_FAILURE(error))
            return {};
        const auto &label = bucket->getLabel();
        all << QString::fromUtf16(label.getBuffer(), label.length());
    }
    return all;
}

QString choose::countryName(const QString &country, const QString &language)
{
    icu::UnicodeString name;
    icu::Locale("", country.toLatin1().constData()).getDisplayCountry(icu::Locale(language.toLatin1().constData()), name);
    return QString::fromUtf16(name.getBuffer(), name.length());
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
