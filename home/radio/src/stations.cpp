#include "stations.h"
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace stations {

/// Each kind, and the words that people wrote for it in Radio Browser.
static const QList<std::pair<QString, QStringList>> &words()
{
    static const QList<std::pair<QString, QStringList>> all{
        {u"news"_s, {u"news"_s, u"talk"_s, u"information"_s, u"nachrichten"_s, u"noticias"_s, u"notícias"_s, u"новости"_s, u"新闻"_s, u"新聞"_s, u"info"_s, u"infos"_s, u"public radio"_s, u"speech"_s}},
        {u"pop"_s, {u"pop"_s, u"top 40"_s, u"top40"_s, u"hits"_s, u"charts"_s, u"adult contemporary"_s, u"hot adult contemporary"_s, u"contemporary hits"_s}},
        {u"oldies"_s, {u"oldies"_s, u"classic hits"_s, u"50s"_s, u"60s"_s, u"70s"_s, u"80s"_s, u"1950s"_s, u"1960s"_s, u"1970s"_s, u"1980s"_s, u"schlager"_s, u"retro"_s}},
        {u"rock"_s, {u"rock"_s, u"classic rock"_s, u"hard rock"_s, u"metal"_s, u"heavy metal"_s, u"indie"_s, u"alternative"_s, u"alternative rock"_s}},
        {u"jazz"_s, {u"jazz"_s, u"smooth jazz"_s, u"blues"_s, u"swing"_s, u"big band"_s, u"classic jazz"_s, u"bossa nova"_s}},
        {u"classical"_s, {u"classical"_s, u"classical music"_s, u"classic music"_s, u"klassik"_s, u"clásica"_s, u"classique"_s, u"opera"_s, u"baroque"_s, u"symphonic"_s, u"klassisk"_s}},
        {u"country"_s, {u"country"_s, u"country music"_s, u"folk"_s, u"classic country"_s, u"bluegrass"_s, u"americana"_s, u"volksmusik"_s}},
        {u"dance"_s, {u"dance"_s, u"electronic"_s, u"house"_s, u"techno"_s, u"trance"_s, u"edm"_s, u"club"_s, u"disco"_s, u"hip hop"_s, u"hip-hop"_s, u"rap"_s, u"rnb"_s}},
        {u"calm"_s, {u"ambient"_s, u"chillout"_s, u"lounge"_s, u"relax"_s, u"relaxation"_s, u"easy listening"_s, u"meditation"_s, u"sleep"_s, u"lofi"_s, u"nature"_s, u"piano"_s}},
        {u"christmas"_s, {u"christmas"_s, u"christmas music"_s, u"xmas"_s, u"weihnachten"_s, u"noel"_s, u"navidad"_s, u"holiday"_s}},
    };
    return all;
}

const QStringList &kinds()
{
    static const QStringList all = [] {
        QStringList names;
        for (const auto &[name, _] : words())
            names << name;
        return names;
    }();
    return all;
}

QString cleaned(const QString &name)
{
    // Nobody knows what a stranger wrote. Nor can it hold up the app for long: once something did not fit, what follows
    // tries no other way to divide the same signs ("++").
    QString out = name.left(200).normalized(QString::NormalizationForm_KC);
    // Signs that turn the writing round or are not seen could make one station look like another.
    out.removeIf([](QChar c) { return c.category() == QChar::Other_Format || c.category() == QChar::Other_Control || c.category() == QChar::Other_PrivateUse; });
    out = out.simplified();
    // "(AAC 192)", "| HQ", "[MP3 128k]", "- 128 Kbps": the app takes care of that by itself.
    static const QRegularExpression quality(u"[\\s|:_-]*[(\\[]?\\s*\\b(?:(?:mp3|aac\\+?+|he-aac|flac|opus|ogg|hls|hq|hd|sd|\\d{2,3}\\s?k(?:bps|bit/s|bit)?)(?:[\\s,/+-]++|(?=[)\\]]|$)))+[)\\]]?$"_s, QRegularExpression::CaseInsensitiveOption);
    // A number alone only counts in brackets: "Radio 100" is a name.
    static const QRegularExpression inside(u"\\s*[(\\[]\\s*(?:mp3|aac\\+?|he-aac|flac|opus|ogg)[\\s,/|-]*\\d{2,3}\\s*[)\\]]$"_s, QRegularExpression::CaseInsensitiveOption);
    for (QString before; before != out;) {
        before = out;
        out.remove(quality).remove(inside);
        while (!out.isEmpty() && u" |:-_,;"_s.contains(out.back()))
            out.chop(1);
        if (out.isEmpty())
            return before;
    }
    // "# ", "- 0 N - ", "-- # ", "__": to stand first in a list by name.
    static const QRegularExpression first(u"^(?:[\\s#*_.!~+|-]++|0+\\s?[0-9A-Z]?\\s*-\\s*+)++(?=[\\p{L}\\d])"_s);
    const QString rest = QString(out).remove(first);
    return (rest.size() >= 2 ? rest : out).left(80);
}

bool isOutside(const QString &address)
{
    const QUrl url(address, QUrl::StrictMode);
    const QString host = url.host().toLower();
    if (!url.isValid() || (url.scheme() != "https"_L1 && url.scheme() != "http"_L1) || host.isEmpty() || !url.userInfo().isEmpty())
        return false;
    QHostAddress number;
    // Also "127.1" and "2130706433", which programs take for a number too.
    if (number.setAddress(host))
        return number.isGlobal() && !number.isPrivateUse() && !number.isInSubnet(QHostAddress(u"100.64.0.0"_s), 10) && !number.isInSubnet(QHostAddress(u"::ffff:0:0"_s), 96)
            && !number.isInSubnet(QHostAddress(u"64:ff9b::"_s), 96);
    if (host.back().isDigit() || host.contains(u':'))
        return false;
    // One word alone, or these endings, are names of the network at home.
    static const QStringList near{u"local"_s, u"localhost"_s, u"lan"_s, u"home"_s, u"internal"_s, u"intranet"_s, u"arpa"_s, u"box"_s, u"localdomain"_s};
    const QString plain = host.endsWith(u'.') ? host.chopped(1) : host;
    return plain.contains(u'.') && !near.contains(plain.section(u'.', -1));
}

static QStringList kindsIn(const QStringList &tags)
{
    QStringList found;
    for (const auto &[name, some] : words())
        if (std::any_of(tags.begin(), tags.end(), [&](const QString &tag) { return some.contains(tag); }))
            found << name;
    return found;
}

QList<Station> read(const QByteArray &answer, bool *good)
{
    const QJsonDocument document = QJsonDocument::fromJson(answer);
    if (good)
        *good = document.isArray();
    QList<Station> all;
    for (const auto &value : document.array()) {
        const QJsonObject one = value.toObject();
        Station station{.id = one[u"stationuuid"].toString(), .name = cleaned(one[u"name"].toString()), .country = one[u"countrycode"].toString().toUpper()};
        // The first is where a list of addresses led to.
        for (const QString &address : {one[u"url_resolved"].toString().trimmed(), one[u"url"].toString().trimmed()})
            if (station.address.isEmpty() && address.size() < 2000 && isOutside(address))
                station.address = address;
        if (station.id.isEmpty() || station.id.size() > 64 || station.name.size() < 2 || station.address.isEmpty())
            continue;
        QStringList tags = one[u"tags"].toString().toLower().split(u',', Qt::SkipEmptyParts);
        for (QString &tag : tags)
            tag = tag.trimmed();
        station.kinds = kindsIn(tags);
        station.about = cleaned(one[u"state"].toString()).left(40);
        station.liked = one[u"clickcount"].toInt();
        all << station;
    }
    return all;
}

/// What two entries of one station have in common.
static QString keyOf(const Station &station)
{
    QString key;
    for (const QChar c : station.name.toCaseFolded())
        if (c.isLetterOrNumber())
            key += c;
    if (key.startsWith("radio"_L1) && key.size() > 8)
        key.remove(0, 5);
    return key.isEmpty() ? station.name : key;
}

/// "BR-KLASSIK" and "BR Klassik" are the same.
static QString plain(const QString &name)
{
    QString out = name.toCaseFolded();
    for (QChar &c : out)
        if (!c.isLetterOrNumber() && !c.isMark())
            c = u' ';
    return out.simplified();
}

QList<Station> arrange(const QList<Station> &all, const QStringList &known)
{
    QList<Station> sorted = all;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Station &a, const Station &b) { return a.liked > b.liked; });
    QSet<QString> seen, sounds;
    QList<Station> once;
    for (const Station &one : std::as_const(sorted)) {
        const QString key = keyOf(one);
        if (seen.contains(key) || sounds.contains(one.address))
            continue;
        seen << key;
        sounds << one.address;
        once << one;
    }
    // Of each that people know only one, or all of them would be one broadcaster's.
    QList<Station> first;
    for (const QString &name : known) {
        const QString start = plain(name);
        for (qsizetype i = 0; i < once.size(); ++i) {
            const QString is = plain(once[i].name);
            // As words of their own: "SWR3" is not in "SWR30".
            const auto at = is.indexOf(start);
            const auto isEnd = [&](qsizetype place) { return place < 0 || place >= is.size() || !is[place].isLetterOrNumber(); };
            if (at >= 0 && isEnd(at - 1) && isEnd(at + start.size())) {
                first << once.takeAt(i);
                break;
            }
        }
    }
    return first + once;
}

QList<Station> ofKind(const QList<Station> &all, const QString &kind)
{
    QList<Station> some;
    std::copy_if(all.begin(), all.end(), std::back_inserter(some), [&](const Station &one) { return kind.isEmpty() || one.kinds.contains(kind); });
    return some;
}

QJsonObject pack(const Station &one)
{
    return {{u"id"_s, one.id}, {u"name"_s, one.name}, {u"address"_s, one.address}, {u"country"_s, one.country}, {u"about"_s, one.about}, {u"kinds"_s, one.kinds.join(u',')}};
}

Station unpack(const QJsonObject &from)
{
    Station one{from[u"id"].toString(), from[u"name"].toString(), from[u"address"].toString(), from[u"country"].toString(), from[u"about"].toString(), from[u"kinds"].toString().split(u',', Qt::SkipEmptyParts)};
    return one.id.isEmpty() || one.name.isEmpty() || !isOutside(one.address) ? Station() : one;
}

QString nowOf(const QString &said, const QString &station)
{
    QString text = said.left(500);
    text.removeIf([](QChar c) { return c.category() == QChar::Other_Format || c.category() == QChar::Other_Control; });
    text = text.simplified().left(200);
    while (!text.isEmpty() && u" -|:"_s.contains(text.front()))
        text.remove(0, 1);
    while (!text.isEmpty() && u" -|:"_s.contains(text.back()))
        text.chop(1);
    const bool anything = std::any_of(text.begin(), text.end(), [](QChar c) { return c.isLetterOrNumber(); });
    // Many send their own name, an address, or the text of their advertising system.
    if (!anything || cleaned(text).compare(station, Qt::CaseInsensitive) == 0 || text.contains("://"_L1) || text.contains("adw_ad"_L1) || text.contains("StreamTitle"_L1) || text.contains("text=\""_L1))
        return {};
    return text;
}

}
