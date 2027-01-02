#include "layout.h"
#include <QRegularExpression>
#include <numeric>

using namespace Qt::StringLiterals;

static QString up(const QString &text)
{
    const QString upper = text.toUpper();
    return upper.size() == text.size() ? upper : text; // "ß" would become two letters
}

static Key keyFrom(QString word)
{
    static const QRegularExpression width(u"^(.+)\\*(\\d+(?:\\.\\d+)?)$"_s);
    static const QHash<QString, Key::Kind> kinds = {
        {u"shift"_s, Key::Shift}, {u"delete"_s, Key::Delete}, {u"enter"_s, Key::Enter}, {u"space"_s, Key::Space},
        {u"globe"_s, Key::Globe}, {u"hide"_s, Key::Hide}, {u"emoji"_s, Key::Emoji}, {u"gap"_s, Key::Gap}};
    Key key;
    if (const auto found = width.match(word); found.hasMatch()) {
        key.wide = qBound(0.25, found.captured(2).toDouble(), 20.0);
        word = found.captured(1);
    }
    if (const auto kind = kinds.constFind(word); kind != kinds.constEnd()) {
        key.kind = *kind;
    } else if (word.startsWith("page:"_L1) && word.count(u':') >= 2) {
        key.kind = Key::Page;
        key.page = word.section(u':', 1, 1);
        key.lower = key.upper = word.section(u':', 2);
    } else {
        key.lower = word;
        key.upper = up(word);
    }
    return key;
}

Layout Layout::read(const QString &id, const QString &text, QString *wrong)
{
    Layout layout;
    layout.id = id;
    static const QRegularExpression heading(u"^\\[([a-z0-9]+)\\]$"_s);
    static const QRegularExpression gap(u"\\s+"_s);
    QString part;
    int number = 0;
    for (const QString &whole : text.split(u'\n')) {
        ++number;
        const QString line = whole.trimmed();
        if (line.isEmpty() || line.startsWith("// "_L1) || line == "//"_L1)
            continue;
        if (const auto found = heading.match(line); found.hasMatch()) {
            part = found.captured(1);
            continue;
        }
        const QStringList words = line.split(gap);
        if (part.isEmpty()) {
            const QString value = line.section(gap, 1);
            if (words[0] == "name"_L1)
                layout.name = value;
            else if (words[0] == "short"_L1)
                layout.brief = value;
            else {
                if (wrong)
                    *wrong = u"line %1: \"%2\" is before the first [page]"_s.arg(number).arg(line);
                return {};
            }
        } else if (part == "more"_L1) {
            layout.more[words[0]] = words.mid(1);
        } else {
            QList<Key> row;
            for (const QString &word : words)
                row << keyFrom(word);
            layout.pages[part] << row;
        }
    }
    if (layout.pages.isEmpty() && wrong)
        *wrong = u"it has no keys"_s;
    if (layout.name.isEmpty())
        layout.name = id;
    if (layout.brief.isEmpty())
        layout.brief = id.left(3).toUpper();
    return layout.pages.isEmpty() ? Layout{} : layout;
}

QString pageFor(Field field)
{
    switch (field) {
    case Field::Digits: return u"digits"_s;
    case Field::Number: return u"number"_s;
    case Field::Phone: return u"phone"_s;
    case Field::Date: return u"date"_s;
    default: return u"letters"_s;
    }
}

Rows rowsFor(const Layout &layout, const Layout &shared, const QString &page, Field field, bool languages, bool emoji)
{
    Rows rows = layout.pages.contains(page) ? layout.pages[page] : shared.pages[page];
    for (auto &row : rows) {
        double spare = 0;
        const auto without = [&](Key::Kind kind) { row.removeIf([&](const Key &key) { if (key.kind == kind) spare += key.wide; return key.kind == kind; }); };
        if (!languages)
            without(Key::Globe);
        if (!emoji)
            without(Key::Emoji);
        const bool last = &row == &rows.back();
        for (Key &key : row) {
            if (key.kind == Key::Space) {
                key.wide += std::exchange(spare, 0);
                key.lower = key.upper = languages && page == "letters"_L1 ? layout.name : QString();
            }
            if (key.kind != Key::Letter)
                continue;
            key.more = layout.more.value(key.lower, shared.more.value(key.lower));
            // What an address needs is where the comma is, which it never has.
            if (last && (field == Field::Email || field == Field::Url)) {
                if (key.lower == ","_L1) {
                    key.lower = key.upper = field == Field::Email ? u"@"_s : u"/"_s;
                    key.more = field == Field::Email ? QStringList{u"_"_s, u"-"_s, u"+"_s} : QStringList{u":"_s, u"-"_s, u"?"_s, u"="_s, u"&"_s, u"#"_s};
                } else if (key.lower == "."_L1) {
                    key.more = {u".com"_s, u".ca"_s, u".org"_s, u".net"_s};
                }
            }
            for (const QString &text : std::as_const(key.more))
                key.moreUpper << up(text);
            if (key.lower.startsWith(u'.'))
                key.moreUpper = key.more;
        }
    }
    return rows;
}

QList<Key> placed(const Rows &rows, double left, double top, double width, double rowHeight)
{
    const auto wideOf = [](const QList<Key> &row) {
        return std::accumulate(row.begin(), row.end(), 0.0, [](double sum, const Key &key) { return sum + key.wide; });
    };
    double widest = 1;
    for (const auto &row : rows)
        widest = qMax(widest, wideOf(row));
    const double unit = width / widest;
    QList<Key> keys;
    for (const auto &row : rows) {
        double x = left + (width - wideOf(row) * unit) / 2;
        for (Key key : row) {
            key.place = {x, top, key.wide * unit, rowHeight};
            x += key.place.width();
            keys << key;
        }
        top += rowHeight;
    }
    return keys;
}

int keyAt(const QList<Key> &keys, QPointF at)
{
    if (keys.isEmpty() || at.y() < keys.first().place.top())
        return -1;
    const double y = qMin(at.y(), keys.last().place.bottom() - 1);
    int best = -1;
    double nearest = 0;
    for (int i = 0; i < keys.size(); ++i) {
        const QRectF &place = keys[i].place;
        if (y < place.top() || y >= place.bottom())
            continue;
        const double away = qMax(0.0, qMax(place.left() - at.x(), at.x() - place.right()));
        if (best < 0 || away < nearest) {
            best = i;
            nearest = away;
        }
    }
    return best >= 0 && keys[best].kind == Key::Gap ? -1 : best;
}
