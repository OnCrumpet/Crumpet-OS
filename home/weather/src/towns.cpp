#include "towns.h"
#include <QFile>
#include <QLocale>
#include <QSet>

using namespace Qt::StringLiterals;

QString Towns::plain(const QString &text)
{
    QString out;
    for (const QChar c : text.normalized(QString::NormalizationForm_KD).toCaseFolded()) {
        // Marks over and under Latin, Greek and Cyrillic letters go. In Hindi or Arabic they are
        // vowels, and part of the word.
        if (c.category() == QChar::Mark_NonSpacing && c.unicode() >= 0x300 && c.unicode() < 0x370)
            continue;
        switch (c.unicode()) {
        case u'ø': out += u'o'; break;
        case u'ł': out += u'l'; break;
        case u'đ': case u'ð': out += u'd'; break;
        case u'ı': out += u'i'; break;
        case u'æ': out += "ae"_L1; break;
        case u'œ': out += "oe"_L1; break;
        case u'þ': out += "th"_L1; break;
        case u'-': case u'\'': case u'’': case u'‘': case u'ʼ': case u'.': case u',': out += u' '; break;
        default: out += c;
        }
    }
    return out.simplified();
}

static QStringList linesOf(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QStringList lines = QString::fromUtf8(file.readAll()).split(u'\n');
    lines.removeLast();
    return lines;
}

void Towns::read()
{
    if (!m_towns.isEmpty())
        return;
    m_regions = linesOf(m_folder + u"/regions.tsv"_s);
    const QStringList lines = linesOf(m_folder + u"/towns.tsv"_s);
    m_towns.reserve(lines.size());
    m_keys.reserve(lines.size());
    for (const QString &line : lines) {
        const auto part = line.split(u'\t');
        if (part.size() != 7)
            continue;
        m_towns << Town{part[0], part[0], part[1], part[2], part[3].isEmpty() ? -1 : part[3].toInt(), part[4].toDouble(), part[5].toDouble(), part[6]};
        m_keys << u'\n' + plain(part[0]) + (part[1].isEmpty() ? QString() : u'\n' + plain(part[1]));
    }
    // Everyone finds a town by its English name as well: that is what keyboards and maps have.
    QStringList spoken{u"en"_s};
    if (m_language != "en"_L1)
        spoken << m_language;
    for (const QString &language : std::as_const(spoken))
        for (const QString &line : linesOf(m_folder + u"/names/"_s + language + u".tsv"_s)) {
            const QString at = line.section(u'\t', 0, 0), name = line.section(u'\t', 1);
            if (at.startsWith(u'r')) {
                if (const int region = at.mid(1).toInt(); language == m_language && region < m_regions.size())
                    m_regions[region] = name;
            } else if (const int town = at.toInt(); town < m_towns.size()) {
                if (language == m_language)
                    m_towns[town].name = name;
                m_keys[town] += u'\n' + plain(name);
            }
        }
}

QList<Towns::Town> Towns::find(const QString &typed, int most)
{
    read();
    // "Paris, Texas": what comes after the comma narrows it down.
    const QString what = plain(typed.section(u',', 0, 0)), where = plain(typed.section(u',', 1));
    if (what.isEmpty())
        return {};
    QList<Town> exact, starts, holds;
    for (qsizetype i = 0; i < m_towns.size(); ++i) {
        const QString &key = m_keys[i];
        const qsizetype at = key.indexOf(what);
        if (at < 0)
            continue;
        const Town &town = m_towns[i];
        if (!where.isEmpty()) {
            const QLocale::Territory land = QLocale::codeToTerritory(town.country);
            if (!plain(regionOf(town)).startsWith(where) && !plain(QLocale::territoryToString(land)).startsWith(where) && town.country.compare(where, Qt::CaseInsensitive) != 0)
                continue;
        }
        if ((key + u'\n').contains(u'\n' + what + u'\n'))
            exact << town;
        else if (key.contains(u'\n' + what))
            starts << town;
        else if (key.contains(u' ' + what))
            holds << town;
        if (exact.size() >= most)
            break;
    }
    return (exact + starts + holds).mid(0, most);
}

QList<Towns::Town> Towns::largest(const QString &country, const QString &zone, int most)
{
    read();
    QList<Town> here, others;
    for (const Town &town : std::as_const(m_towns)) {
        if (town.country != country)
            continue;
        (town.zone == zone ? here : others) << town;
        if (here.size() >= most)
            break;
    }
    return (here + others).mid(0, most);
}

QString Towns::regionOf(const Town &town)
{
    read();
    return m_regions.value(town.region);
}

QStringList Towns::countries()
{
    read();
    QSet<QString> all;
    for (const Town &town : std::as_const(m_towns))
        all << town.country;
    return all.values();
}
