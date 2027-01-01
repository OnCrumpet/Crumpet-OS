#include "shows.h"
#include "stations.h"
#include <QDateTime>
#include <QHash>
#include <QTimeZone>
#include <QXmlStreamReader>
#include <algorithm>
#include <zlib.h>

using namespace Qt::StringLiterals;

namespace shows {

static constexpr qsizetype largest = 200'000'000;

const QString &kinds()
{
    // As in Crumpet Fetch (crates/fetch/src/listen/podcasts.rs), which makes the list.
    static const QString all = u"nctshiwbleafpmvgkro"_s;
    return all;
}

/// One line that can be shown: without signs that turn the writing round or are not seen.
static QString line(const QString &text, int most)
{
    QString out = text.left(4 * most);
    out.removeIf([](QChar c) { return (c.category() == QChar::Other_Format && c != QChar(0x200d) && c != QChar(0x200c)) || c.category() == QChar::Other_PrivateUse; });
    for (QChar &c : out)
        if (c.category() == QChar::Other_Control)
            c = u' ';
    out = out.simplified();
    return out.size() <= most ? out : out.left(most - 1).trimmed() + u'…';
}

QString safe(const QString &address)
{
    QString out = address.trimmed();
    if (out.startsWith("http://"_L1, Qt::CaseInsensitive))
        out = u"https://"_s + out.mid(7);
    // Some are written with a space or a letter that has no place in an address.
    if (out.size() > 4000 || !stations::isOutside(out))
        return {};
    return out;
}

QString plain(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (const QChar c : text.normalized(QString::NormalizationForm_KD)) {
        if (c.category() == QChar::Mark_NonSpacing && c.unicode() < 0x370)
            continue; // What is above and below Latin letters. In Hindi or Arabic a mark belongs to the word.
        if (c == u'\'' || c == u'’')
            continue;
        if (c.isLetterOrNumber() || c.isMark() || c.isSurrogate()) {
            switch (const QChar small = c.toLower(); small.unicode()) {
            case u'ß': out += "ss"_L1; break;
            case u'æ': out += "ae"_L1; break;
            case u'œ': out += "oe"_L1; break;
            case u'ø': out += u'o'; break;
            case u'ł': out += u'l'; break;
            case u'đ': out += u'd'; break;
            case u'ı': out += u'i'; break;
            default: out += small;
            }
        } else if (!out.isEmpty() && out.back() != u' ') {
            out += u' ';
        }
    }
    return out.trimmed().normalized(QString::NormalizationForm_C);
}

/// Nothing if it is broken off or too much.
static QByteArray unpacked(const QByteArray &packed)
{
    z_stream stream{};
    if (inflateInit2(&stream, 16 + MAX_WBITS) != Z_OK)
        return {};
    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(packed.constData()));
    stream.avail_in = uInt(packed.size());
    QByteArray out, part(1'000'000, Qt::Uninitialized);
    int how = Z_OK;
    while (how == Z_OK && out.size() < largest) {
        stream.next_out = reinterpret_cast<Bytef *>(part.data());
        stream.avail_out = uInt(part.size());
        how = inflate(&stream, Z_NO_FLUSH);
        out.append(part.constData(), part.size() - stream.avail_out);
    }
    inflateEnd(&stream);
    return how == Z_STREAM_END ? out : QByteArray();
}

// number, standing, language, flags, kinds, name, makers, feed, picture, about
enum Field { Number, Standing, Language, Flags, Kinds, Name, By, Address, Picture, About, Fields };

static QList<QByteArrayView> fieldsOf(QByteArrayView text)
{
    QList<QByteArrayView> out;
    for (qsizetype from = 0; out.size() < Fields;) {
        const auto to = text.indexOf('\t', from);
        out << text.sliced(from, (to < 0 ? text.size() : to) - from);
        if (to < 0)
            break;
        from = to + 1;
    }
    return out;
}

static quint16 codeOf(QByteArrayView language)
{
    if (language.size() < 2 || (language.size() > 2 && language[2] != '-' && language[2] != '_'))
        return 0;
    const auto small = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; };
    const char a = small(language[0]), b = small(language[1]);
    return a < 'a' || a > 'z' || b < 'a' || b > 'z' ? 0 : quint16(a << 8 | b);
}

static QString nameOf(quint16 code) { return code ? QString(QChar(code >> 8)) + QChar(code & 0xff) : QString(); }

List List::read(const QByteArray &packed)
{
    List out;
    out.m_text = unpacked(packed);
    // A newer form gets another number, and a file of its own.
    if (!out.m_text.startsWith("crumpet podcasts 1 "))
        return {};
    QHash<quint16, int> count;
    const QByteArrayView text(out.m_text);
    for (qsizetype from = text.indexOf('\n') + 1; from > 0 && from < text.size();) {
        auto to = text.indexOf('\n', from);
        if (to < 0)
            to = text.size();
        const auto fields = fieldsOf(text.sliced(from, to - from));
        if (fields.size() == Fields && !fields[Name].trimmed().isEmpty() && !fields[Address].isEmpty()) {
            const quint16 language = codeOf(fields[Language]);
            ++count[language];
            out.m_lines << Line{int(from), int(out.m_plain.size()), language, fields[Flags].contains('e')};
            const QString name = QString::fromUtf8(fields[Name]), key = plain(name);
            // One of nothing but signs is found by its signs.
            out.m_plain += (key.isEmpty() ? name.simplified().toLower() : key).toUtf8() + '\0' + plain(QString::fromUtf8(fields[By])).toUtf8() + '\0';
        }
        from = to + 1;
    }
    count.remove(0);
    QList<quint16> codes = count.keys();
    std::sort(codes.begin(), codes.end(), [&](quint16 a, quint16 b) { return count[a] != count[b] ? count[a] > count[b] : a < b; });
    for (const quint16 code : std::as_const(codes))
        out.m_languages << nameOf(code);
    return out;
}

Show List::at(int index) const
{
    if (index < 0 || index >= m_lines.size())
        return {};
    const Line &one = m_lines[index];
    auto end = m_text.indexOf('\n', one.start);
    const auto fields = fieldsOf(QByteArrayView(m_text).sliced(one.start, (end < 0 ? m_text.size() : end) - one.start));
    const auto text = [&](Field field, int most) { return line(QString::fromUtf8(fields[field]), most); };
    return {.feed = safe(QString::fromUtf8(fields[Address])), .name = text(Name, 200), .by = text(By, 120), .about = textOf(QString::fromUtf8(fields[About]), 300),
        .cover = safe(QString::fromUtf8(fields[Picture])), .language = nameOf(one.language), .kinds = text(Kinds, 8), .grown = one.grown};
}

bool List::isOf(int index, const QString &feed) const
{
    // The list can still have it with http.
    const QByteArray rest = feed.section(u"://"_s, 1).toUtf8();
    auto end = m_text.indexOf('\n', m_lines[index].start);
    const auto fields = fieldsOf(QByteArrayView(m_text).sliced(m_lines[index].start, (end < 0 ? m_text.size() : end) - m_lines[index].start));
    return !rest.isEmpty() && fields[Address].trimmed().endsWith(rest) && at(index).feed == feed;
}

int List::find(const QString &feed) const
{
    for (int i = 0; i < m_lines.size(); ++i)
        if (isOf(i, feed))
            return i;
    return -1;
}

QStringList List::grownOf(const QStringList &feeds) const
{
    QStringList out;
    for (int i = 0; i < m_lines.size(); ++i)
        if (m_lines[i].grown)
            for (const QString &feed : feeds)
                if (isOf(i, feed) && !out.contains(feed))
                    out << feed;
    return out;
}

QList<int> List::of(const QString &kind, const QString &language, bool grown) const
{
    const char letter = kind.isEmpty() ? 0 : kind[0].toLatin1();
    const quint16 code = codeOf(language.toLatin1());
    QList<int> out;
    for (int i = 0; i < m_lines.size(); ++i) {
        const Line &one = m_lines[i];
        if ((one.grown && !grown) || (code && one.language != code))
            continue;
        if (letter) {
            auto end = m_text.indexOf('\n', one.start);
            if (!fieldsOf(QByteArrayView(m_text).sliced(one.start, (end < 0 ? m_text.size() : end) - one.start))[Kinds].contains(letter))
                continue;
        }
        out << i;
    }
    return out;
}

QList<int> List::named(const QString &words, const QString &language, bool grown) const
{
    const QString key = plain(words);
    const QByteArray typed = (key.isEmpty() ? words.simplified().toLower() : key).toUtf8();
    if (typed.isEmpty())
        return of({}, {}, grown);
    const QList<QByteArray> each = typed.split(' ');
    const quint16 code = codeOf(language.toLatin1());
    QList<std::pair<int, int>> found; // How far, and which
    for (int i = 0; i < m_lines.size(); ++i) {
        const Line &one = m_lines[i];
        if (one.grown && !grown)
            continue;
        const QByteArrayView name(m_plain.constData() + one.plain), by(name.end() + 1);
        int far = 0;
        if (name == typed || (name.startsWith("the ") && name.sliced(4) == typed))
            far = 0;
        else if (name.startsWith(typed))
            far = 2;
        else if (std::all_of(each.begin(), each.end(), [&](const QByteArray &word) { return name.contains(word); }))
            far = 4;
        else if (std::all_of(each.begin(), each.end(), [&](const QByteArray &word) { return name.contains(word) || by.contains(word); }))
            far = 6;
        else
            continue;
        found.append({far + (code && one.language != code ? 1 : 0), i});
    }
    std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QList<int> out;
    for (const auto &[far, index] : std::as_const(found))
        out << index;
    return out;
}

/// The signs that are written as "&name;". QXmlStreamReader knows five of them, and stops at all others.
static QString signOf(QStringView name)
{
    static const QHash<QString, QString> known{{u"amp"_s, u"&"_s}, {u"lt"_s, u"<"_s}, {u"gt"_s, u">"_s}, {u"quot"_s, u"\""_s}, {u"apos"_s, u"'"_s}, {u"nbsp"_s, u" "_s},
        {u"ndash"_s, u"–"_s}, {u"mdash"_s, u"—"_s}, {u"hellip"_s, u"…"_s}, {u"lsquo"_s, u"‘"_s}, {u"rsquo"_s, u"’"_s}, {u"ldquo"_s, u"“"_s}, {u"rdquo"_s, u"”"_s},
        {u"bdquo"_s, u"„"_s}, {u"laquo"_s, u"«"_s}, {u"raquo"_s, u"»"_s}, {u"bull"_s, u"•"_s}, {u"middot"_s, u"·"_s}, {u"copy"_s, u"©"_s}, {u"reg"_s, u"®"_s}, {u"trade"_s, u"™"_s},
        {u"euro"_s, u"€"_s}, {u"pound"_s, u"£"_s}, {u"deg"_s, u"°"_s}, {u"auml"_s, u"ä"_s}, {u"ouml"_s, u"ö"_s}, {u"uuml"_s, u"ü"_s}, {u"Auml"_s, u"Ä"_s}, {u"Ouml"_s, u"Ö"_s},
        {u"Uuml"_s, u"Ü"_s}, {u"szlig"_s, u"ß"_s}, {u"eacute"_s, u"é"_s}, {u"egrave"_s, u"è"_s}, {u"ecirc"_s, u"ê"_s}, {u"agrave"_s, u"à"_s}, {u"aacute"_s, u"á"_s}, {u"acirc"_s, u"â"_s},
        {u"ccedil"_s, u"ç"_s}, {u"iacute"_s, u"í"_s}, {u"oacute"_s, u"ó"_s}, {u"ocirc"_s, u"ô"_s}, {u"uacute"_s, u"ú"_s}, {u"ugrave"_s, u"ù"_s}, {u"ntilde"_s, u"ñ"_s}, {u"atilde"_s, u"ã"_s},
        {u"otilde"_s, u"õ"_s}, {u"iexcl"_s, u"¡"_s}, {u"iquest"_s, u"¿"_s}, {u"oslash"_s, u"ø"_s}, {u"aring"_s, u"å"_s}, {u"aelig"_s, u"æ"_s}};
    if (name.startsWith(u'#')) {
        bool good = false;
        const bool hex = name.size() > 1 && (name[1] == u'x' || name[1] == u'X');
        const uint code = name.sliced(hex ? 2 : 1).toUInt(&good, hex ? 16 : 10);
        return good && code >= 32 && code <= 0x10ffff && !(code >= 0xd800 && code < 0xe000) ? QString::fromUcs4(reinterpret_cast<const char32_t *>(&code), 1) : QString();
    }
    return known.value(name.toString());
}

QString textOf(const QString &html, int most)
{
    const QStringView all = QStringView(html).left(20'000);
    QString out;
    for (qsizetype i = 0; i < all.size(); ++i) {
        const QChar c = all[i];
        if (c == u'<') {
            // "a < b" is no tag.
            const auto end = i + 1 < all.size() && (all[i + 1].isLetter() || all[i + 1] == u'/' || all[i + 1] == u'!') ? all.indexOf(u'>', i) : -1;
            if (end > 0) {
                const QString tag = all.sliced(i + 1, end - i - 1).toString().toLower();
                static const QStringList breaks{u"br"_s, u"p"_s, u"/p"_s, u"li"_s, u"div"_s, u"/div"_s, u"h1"_s, u"h2"_s, u"h3"_s, u"tr"_s};
                QString name;
                for (const QChar letter : tag) {
                    if (!letter.isLetterOrNumber() && !(letter == u'/' && name.isEmpty()))
                        break;
                    name += letter;
                }
                if (breaks.contains(name))
                    out += u'\n';
                i = end;
                continue;
            }
        } else if (c == u'&') {
            if (const auto end = all.sliced(i, qMin<qsizetype>(12, all.size() - i)).indexOf(u';'); end > 1) {
                if (const QString sign = signOf(all.sliced(i + 1, end - 1)); !sign.isEmpty()) {
                    out += sign;
                    i += end;
                    continue;
                }
            }
        }
        out += c == u'\r' ? QChar(u'\n') : c;
    }
    QStringList lines;
    for (const QString &one : out.split(u'\n'))
        if (const QString text = line(one, most); !text.isEmpty())
            lines << text;
    out = lines.join(u'\n');
    return out.size() <= most ? out : out.left(most - 1).trimmed() + u'…';
}

/// "3723", "62:03" or "1:02:03".
static int secondsOf(const QString &text)
{
    qint64 all = 0;
    for (const QString &part : text.trimmed().split(u':')) {
        bool good = false;
        const int number = part.section(u'.', 0, 0).trimmed().toInt(&good);
        if (!good || number < 0 || all > 10'000'000)
            return 0;
        all = all * 60 + number;
    }
    return all <= 7 * 24 * 3600 ? int(all) : 0;
}

/// "Fri, 26 Dec 2026 05:00:00 GMT", and what people make of it. Qt reads a zone only as a number.
static qint64 dayOf(const QString &text)
{
    QStringList words = text.simplified().split(u' ');
    if (!words.isEmpty() && !words[0].isEmpty() && !words[0][0].isDigit())
        words.removeFirst(); // The day of the week, now and then in another language
    if (words.size() < 3)
        return qMax<qint64>(0, QDateTime::fromString(text.trimmed(), Qt::ISODate).toSecsSinceEpoch());
    static const QStringList months{u"jan"_s, u"feb"_s, u"mar"_s, u"apr"_s, u"may"_s, u"jun"_s, u"jul"_s, u"aug"_s, u"sep"_s, u"oct"_s, u"nov"_s, u"dec"_s};
    const int year = words[2].toInt();
    const QDate date(year < 100 ? year + 2000 : year, int(months.indexOf(words[1].left(3).toLower())) + 1, words[0].toInt());
    const QStringList clock = words.value(3).split(u':');
    const QTime time(clock.value(0).toInt(), clock.value(1).toInt(), clock.value(2).section(u'.', 0, 0).toInt());
    static const QHash<QString, int> zones{{u"EDT"_s, -4}, {u"EST"_s, -5}, {u"CDT"_s, -5}, {u"CST"_s, -6}, {u"MDT"_s, -6}, {u"MST"_s, -7}, {u"PDT"_s, -7}, {u"PST"_s, -8}};
    const QString zone = words.value(4);
    int behind = zones.value(zone.toUpper()) * 3600;
    if (zone.size() >= 5 && (zone[0] == u'+' || zone[0] == u'-'))
        behind = (zone[0] == u'-' ? -1 : 1) * (zone.sliced(1, 2).toInt() * 3600 + zone.right(2).toInt() * 60);
    return date.isValid() ? qMax<qint64>(0, QDateTime(date, time.isValid() ? time : QTime(0, 0), QTimeZone::UTC).toSecsSinceEpoch() - behind) : 0;
}

/// What an element of a show or an episode says. Only what is right in it counts, or a little deeper where that is the form.
struct Said {
    QString name, otherName, by, owner, about, cover, number, day, length, grown, address, kind, language;
};

static bool isYes(const QString &text) { return QStringList{u"yes"_s, u"true"_s, u"explicit"_s}.contains(text.trimmed().toLower()); }

static void keep(Said &said, const QString &inside, const QString &name, const QString &text)
{
    const auto first = [&](QString &place) { if (place.trimmed().isEmpty()) place = text; };
    if (inside == "channel"_L1 || inside == "item"_L1) {
        if (name == "title"_L1) said.name = text;
        else if (name == "itunes:title"_L1) said.otherName = text;
        else if (name == "itunes:author"_L1) said.by = text;
        else if (name == "itunes:explicit"_L1) said.grown = text;
        else if (name == "itunes:type"_L1) said.kind = text;
        else if (name == "itunes:duration"_L1) said.length = text;
        else if (name == "language"_L1) said.language = text;
        else if (name == "guid"_L1) said.number = text;
        else if (name == "pubdate"_L1) said.day = text;
        // The longest of the places that there are for it.
        else if (name == "description"_L1 || name == "itunes:summary"_L1 || name == "content:encoded"_L1) { if (text.size() > said.about.size()) said.about = text; }
    } else if (inside == "image"_L1 && name == "url"_L1) {
        first(said.cover);
    } else if (inside == "itunes:owner"_L1 && name == "itunes:name"_L1) {
        said.owner = text;
    }
}

static Feed readOnce(const QByteArray &xml, const QString &address, bool *broken)
{
    static constexpr int most = 3000, deepest = 64, tooDeep = 1000;
    QXmlStreamReader in(xml);
    in.setNamespaceProcessing(false); // Many use "itunes:" without saying what it is.
    class Signs : public QXmlStreamEntityResolver { QString resolveUndeclaredEntity(const QString &name) override { const QString sign = signOf(name); return sign.isEmpty() ? u" "_s : sign; } } signs;
    in.setEntityResolver(&signs);
    Feed out;
    Said show, item;
    bool isFeed = false, inItem = false, live = false;
    int depth = 0;
    QStringList inside;
    QString words;
    const auto episode = [&] {
        // As it is written: some only answer without https.
        const QString sound = item.address.trimmed();
        if (sound.size() > 4000 || !stations::isOutside(sound))
            return;
        Episode one{.id = line(item.number, 500), .name = line(textOf(item.name.trimmed().isEmpty() ? item.otherName : item.name, 300), 300), .about = textOf(item.about, 3000), .address = sound,
            .cover = safe(item.cover), .day = dayOf(item.day), .length = secondsOf(item.length), .grown = isYes(item.grown)};
        if (one.id.isEmpty())
            one.id = sound.left(500);
        if (one.name.isEmpty())
            one.name = line(one.about, 80);
        out.episodes << one;
    };
    while (!in.atEnd() && out.episodes.size() < most) {
        switch (in.readNext()) {
        case QXmlStreamReader::DTD:
            // No feed needs one, and it can make a few words into more than fits into the memory.
            return {};
        case QXmlStreamReader::StartElement: {
            const QString name = in.qualifiedName().left(40).toString().toLower();
            if (depth == 0)
                isFeed = name == "rss"_L1 || name == "rdf:rdf"_L1;
            if (!isFeed)
                return {};
            if (name == "item"_L1 || name == "podcast:liveitem"_L1) {
                item = {};
                inItem = true;
                live = name != "item"_L1; // What is on the air at some hour
            } else if (name == "enclosure"_L1 && inItem && item.address.isEmpty()) {
                const auto type = in.attributes().value("type"_L1);
                if (!type.startsWith("video/"_L1, Qt::CaseInsensitive) && !type.startsWith("image/"_L1, Qt::CaseInsensitive) && !type.contains("pdf"_L1, Qt::CaseInsensitive))
                    item.address = in.attributes().value("url"_L1).toString();
            } else if (name == "itunes:image"_L1) {
                (inItem ? item : show).cover = in.attributes().value("href"_L1).toString();
            }
            // Nothing real is this deep. The reader remembers all that is open, so what goes on and on is left.
            if (++depth > tooDeep)
                return {};
            if (depth <= deepest)
                inside << name;
            words.clear();
            break;
        }
        case QXmlStreamReader::Characters:
            if (words.size() < 200'000)
                words += in.text();
            break;
        case QXmlStreamReader::EndElement: {
            if (--depth >= deepest)
                break;
            const QString name = inside.takeLast();
            if (name == "item"_L1 || name == "podcast:liveitem"_L1) {
                if (inItem && !live)
                    episode();
                inItem = false;
            } else if (!inside.isEmpty()) {
                keep(inItem ? item : show, inside.constLast(), name, words);
            }
            words.clear();
            break;
        }
        default:
            break;
        }
    }
    *broken = in.hasError();
    out.about = textOf(show.about, 3000);
    out.inOrder = show.kind.trimmed().compare("serial"_L1, Qt::CaseInsensitive) == 0;
    out.show = {.feed = address, .name = line(textOf(show.name, 200), 200), .by = line(textOf(show.by.trimmed().isEmpty() ? show.owner : show.by, 120), 120), .about = line(out.about, 300),
        .cover = safe(show.cover), .language = nameOf(codeOf(show.language.trimmed().toLatin1())), .grown = isYes(show.grown)};
    // Most are in this order already. One without a day stays beside the one before it.
    qint64 before = 0;
    for (const Episode &one : std::as_const(out.episodes))
        if (!before)
            before = one.day;
    QList<std::pair<qint64, Episode>> dated;
    for (const Episode &one : std::as_const(out.episodes)) {
        before = one.day ? one.day : before;
        dated.append({before, one});
    }
    std::stable_sort(dated.begin(), dated.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    out.episodes.clear();
    for (const auto &[day, one] : std::as_const(dated))
        out.episodes << one;
    return out;
}

/// Without signs that stop the reader: a "&" that stands alone, and what is no text at all.
static QByteArray mended(const QByteArray &xml)
{
    QByteArray out;
    out.reserve(xml.size() + 1000);
    for (qsizetype i = 0; i < xml.size(); ++i) {
        const char c = xml[i];
        if (uchar(c) < 32 && c != '\n' && c != '\t' && c != '\r')
            continue;
        out += c;
        if (c != '&')
            continue;
        qsizetype end = i + 1;
        while (end < xml.size() && end < i + 12 && (isalnum(uchar(xml[end])) || xml[end] == '#'))
            ++end;
        if (end == i + 1 || end >= xml.size() || xml[end] != ';')
            out += "amp;";
    }
    return out;
}

Feed readFeed(const QByteArray &xml, const QString &address)
{
    // Some begin with an empty line, which the reader takes for an error.
    qsizetype start = 0;
    while (start < xml.size() && isspace(uchar(xml[start])))
        ++start;
    bool broken = false;
    Feed out = readOnce(start ? xml.sliced(start) : xml, address, &broken);
    if (broken) {
        // Of one that breaks off, what came before is kept.
        Feed again = readOnce(mended(xml.sliced(start)), address, &broken);
        if (again.episodes.size() > out.episodes.size())
            out = again;
    }
    if (out.show.name.isEmpty())
        return {};
    return out;
}

QJsonObject pack(const Show &one)
{
    return {{u"feed"_s, one.feed}, {u"name"_s, one.name}, {u"by"_s, one.by}, {u"cover"_s, one.cover}, {u"language"_s, one.language}, {u"kinds"_s, one.kinds}, {u"grown"_s, one.grown}};
}

Show unpack(const QJsonObject &from)
{
    Show one{.feed = safe(from[u"feed"].toString()), .name = from[u"name"].toString(), .by = from[u"by"].toString(), .cover = safe(from[u"cover"].toString()),
        .language = from[u"language"].toString(), .kinds = from[u"kinds"].toString(), .grown = from[u"grown"].toBool()};
    return one.feed.isEmpty() || one.name.isEmpty() ? Show() : one;
}

}
