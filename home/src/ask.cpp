#include "ask.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <algorithm>

using namespace Qt::StringLiterals;

/// As it was written, and beside it as it is compared: small letters without accents, and one space between
/// words, or none in languages that hardly use them.
class Ask::Line
{
public:
    Line(const QString &text, bool together, bool splits) : m_together(together), m_splits(splits)
    {
        // Full-width letters and the like become ordinary ones.
        m_said = text.normalized(QString::NormalizationForm_KC);
        for (qsizetype i = 0; i < m_said.size(); ++i) {
            QChar c = m_said[i];
            if (c == u'’')
                c = u'\'';
            const bool inside = !m_plain.isEmpty() && m_plain.back() != u' ' && (i + 1 < m_said.size() ? m_said[i + 1].isLetterOrNumber() : splits); // l' alone, in the lists
            if (c == u'\'' && inside) {
                add(c, i);
                if (splits)
                    add(u' ', i);
            } else if (c == QChar(0x0901)) { // हूँ and हूं are the same word.
                add(QChar(0x0902), i);
            } else if (c.isMark()) {
                // Hindi and Japanese mean another letter by it, the others only an accent. The dot under a Hindi letter
                // is often left out.
                if (c.script() == QChar::Script_Devanagari && c != QChar(0x093c))
                    add(c, i);
            } else if (c.isLetterOrNumber() || c.isSurrogate()) {
                const auto script = c.script();
                const bool accents = script == QChar::Script_Latin || script == QChar::Script_Cyrillic || script == QChar::Script_Greek || script == QChar::Script_Arabic || script == QChar::Script_Devanagari;
                const QString parts = accents ? QString(c).normalized(QString::NormalizationForm_KD) : QString(c);
                for (const QChar part : parts == u"ß"_s ? u"ss"_s : parts)
                    if (!part.isMark())
                        add(part.toLower(), i);
            } else if (!together && !m_plain.isEmpty() && m_plain.back() != u' ')
                add(u' ', i);
        }
        while (m_plain.endsWith(u' '))
            drop(m_plain.size() - 1, 1);
    }
    const QString &plain() const { return m_plain; }
    bool isEmpty() const { return m_plain.isEmpty(); }
    /// The words as they were written, from the first that is left to the last.
    QString said() const { return isEmpty() ? QString() : m_said.mid(m_from.first(), upTo() - m_from.first()).simplified(); }
    QStringList words() const { return m_together ? QStringList{m_plain} : m_plain.split(u' ', Qt::SkipEmptyParts); }

    /// Takes it off the start or the end. Never all that is there, and not where one of `unless` follows: 放松 is to
    /// relax, and 放 to play.
    bool take(const QString &phrase, bool atEnd, const QString &unless = {})
    {
        const qsizetype size = phrase.size();
        if (!size || size >= m_plain.size() || !(atEnd ? m_plain.endsWith(phrase) : m_plain.startsWith(phrase)))
            return false;
        if (!m_together && m_plain[atEnd ? m_plain.size() - size - 1 : size] != u' ')
            return false;
        if (!atEnd && unless.contains(m_plain[size]))
            return false;
        drop(atEnd ? m_plain.size() - size : 0, size);
        trim();
        return true;
    }
    /// Takes it out wherever it stands, also when nothing is left. `instead` stands there then.
    bool takeOut(const QString &phrase, const QString &instead = {})
    {
        if (phrase.isEmpty())
            return false;
        for (qsizetype at = 0; (at = m_plain.indexOf(phrase, at)) >= 0; ++at) {
            const qsizetype after = at + phrase.size();
            if (!m_together && ((at && m_plain[at - 1] != u' ') || (after < m_plain.size() && m_plain[after] != u' ')))
                continue;
            if (!instead.isEmpty()) {
                *this = Line(m_said.left(m_from[at]) + u' ' + instead + u' ' + m_said.mid(m_from[after - 1] + 1), m_together, m_splits);
                return true;
            }
            for (qsizetype i = m_from[at]; i <= m_from[after - 1]; ++i) // It may be in the middle of what is said.
                m_said[i] = u' ';
            drop(at, phrase.size());
            if (!m_together && at && at < m_plain.size()) // two spaces
                drop(at, 1);
            trim();
            return true;
        }
        return false;
    }

private:
    void add(QChar c, qsizetype from)
    {
        // The TV's own keyboard has no Chinese signs in Japanese, so people type じゃず for ジャズ.
        if (c >= QChar(0x30a1) && c <= QChar(0x30f6))
            c = QChar(c.unicode() - 0x60);
        m_plain += c;
        m_from << from;
    }
    void drop(qsizetype at, qsizetype count) { m_plain.remove(at, count); m_from.remove(at, count); }
    void trim()
    {
        while (m_plain.startsWith(u' '))
            drop(0, 1);
        while (m_plain.endsWith(u' '))
            drop(m_plain.size() - 1, 1);
    }
    /// With what belongs to the last letter, such as an accent that is a sign of its own.
    qsizetype upTo() const
    {
        qsizetype end = m_from.last() + 1;
        while (end < m_said.size() && m_said[end].isMark())
            ++end;
        return end;
    }
    bool m_together, m_splits;
    QString m_said, m_plain;
    QList<qsizetype> m_from;
};

/// Stands for a name or an address while the words around it are read, so that none of its own is taken for an order.
static const QString stand = u"qxqxq"_s;

struct Ask::Said {
    Line rest;          ///< without what only says to do something with it
    QSet<int> verbs;
    bool has(Verb verb) const { return verbs.contains(verb); }
    bool any() const { return has(Open) || has(Hear) || has(See) || has(Want) || has(Get); }
};

Ask::Ask(const QString &folder, const QString &browser, QObject *parent)
    : QObject(parent), m_folder(folder), m_browser(browser), m_words(read(u"en"_s)), m_english(m_words)
{
}

void Ask::setLanguage(const QString &language)
{
    m_words = read(language.section(u'_', 0, 0).section(u'-', 0, 0));
}

Ask::Words Ask::read(const QString &language) const
{
    Words words;
    QFile file(m_folder + u'/' + language + u".json"_s);
    if (!file.open(QIODevice::ReadOnly))
        return words;
    const QJsonObject all = QJsonDocument::fromJson(file.readAll()).object();
    words.together = all[u"together"_s].toBool();
    words.splits = language == "fr"_L1 || language == "it"_L1;
    const auto list = [&](const QJsonValue &from) {
        QStringList plain;
        for (const QJsonValue &one : from.toArray())
            plain << Line(one.toString(), words.together, words.splits).plain();
        // The longest first: "show me" before "show".
        std::stable_sort(plain.begin(), plain.end(), [](const QString &a, const QString &b) { return a.size() > b.size(); });
        return plain;
    };
    const auto phrases = [&](const QJsonObject &from) {
        QList<Phrase> found;
        const std::pair<QString, Verb> verbs[] = {{u"open"_s, Open}, {u"hear"_s, Hear}, {u"see"_s, See}, {u"want"_s, Want}, {u"get"_s, Get}, {u"polite"_s, Polite}};
        const QStringList polite = list(from[u"polite"_s]), maybe = list(from[u"maybe"_s]);
        for (const auto &[name, verb] : verbs)
            for (const QString &one : list(from[name]))
                found << Phrase{one, verb, verb == Want && polite.contains(one)};
        for (const QString &one : maybe)
            found << Phrase{one, Polite, false, true};
        const QJsonObject unless = from[u"unless"_s].toObject();
        for (Phrase &phrase : found)
            phrase.unless = unless[phrase.words].toString();
        std::stable_sort(found.begin(), found.end(), [](const Phrase &a, const Phrase &b) { return a.words.size() > b.words.size(); });
        return found;
    };
    words.start = phrases(all[u"start"_s].toObject());
    words.end = phrases(all[u"end"_s].toObject());
    words.articles = list(all[u"articles"_s]);
    words.joins = list(all[u"joins"_s]);
    words.joinsOrTitle = list(all[u"joinsOrTitle"_s]); // 고양이 is a cat, and 라디오가 the radio.
    words.wishes = list(all[u"wishes"_s]); // the verbs that these stand before: 재즈가 듣고 싶어
    words.goTo = list(all[u"goTo"_s]); // 去 is "go to" before an address or a name, and the start of 去年, last year.
    words.I = list(all[u"i"_s]);
    words.weather = list(all[u"weather"_s]);
    for (const QJsonValue &one : all[u"thens"_s].toArray()) // with their spaces, as they are looked for between words
        words.thens << (words.together ? Line(one.toString(), true, false).plain() : one.toString());
    for (const QJsonValue &one : all[u"around"_s].toArray())
        words.around << std::pair{one[0].toString(), one[1].toString()};
    const QJsonObject other = all[u"apps"_s].toObject();
    for (auto one = other.begin(); one != other.end(); ++one)
        words.apps[u"io.github.oncrumpet."_s + one.key()] = list(one.value());
    words.beside = list(all[u"beside"_s]);
    words.onYouTube = list(all[u"onYoutube"_s]);
    words.youTube = list(all[u"youtube"_s]);
    words.asks = list(all[u"asks"_s]);
    words.games = list(all[u"games"_s]);
    const QJsonObject kinds = all[u"kinds"_s].toObject();
    for (auto one = kinds.begin(); one != kinds.end(); ++one)
        words.kinds[one.key()] = list(one.value());
    return words;
}

/// 재즈가 or 게임이: the last sign can tie the word to its verb. 가 follows an open syllable and 이 a closed one, so
/// 음악가, a musician, is no 음악 with 가. But 고양이 is a cat: `least` signs have to be left.
static bool untie(auto &line, const auto &words, qsizetype least = 4)
{
    for (const QString &join : words.joinsOrTitle) {
        const QString plain = line.plain();
        const qsizetype left = plain.size() - join.size();
        if (left < 1 || !plain.endsWith(join))
            continue;
        const ushort before = plain[left - 1].unicode();
        const bool letters = before < 0x80, open = before >= 0xac00 && (before - 0xac00) % 28 == 0, isGa = join == u"가"_s;
        return (letters || (open == isGa && left >= (isGa ? qMin(least, 2) : least))) && line.take(join, true);
    }
    return false;
}

Ask::Said Ask::listen(const QString &sentence, const Words &words) const
{
    Said said{Line(sentence, words.together, words.splits), {}};
    for (bool more = true; more;) {
        more = false;
        for (const bool atEnd : {false, true})
            for (const Phrase &phrase : atEnd ? words.end : words.start)
                if (said.rest.take(phrase.words, atEnd, phrase.unless)) {
                    said.verbs << phrase.verb;
                    more = true;
                    // ジャズ を 流して: the を goes with the verb.
                    if (atEnd)
                        for (const QString &join : words.joins)
                            if (said.rest.take(join, true))
                                break;
                    if (atEnd && words.wishes.contains(phrase.words))
                        untie(said.rest, words);
                    break;
                }
    }
    return said;
}

/// What to look for. Unlike `listen` it takes only the order off, as a title can go on with the same words:
/// "watch Now You See Me", "play Play Misty for Me". In doubt a word stays: one too many finds the same, and
/// one that is missing does not.
std::optional<Ask::Verb> Ask::keepTitle(Line &line, const Words &words) const
{
    const auto next = [&line](const QList<Phrase> &list, bool atEnd) {
        for (const Phrase &phrase : list)
            if (!phrase.maybe && line.take(phrase.words, atEnd, phrase.unless))
                return &phrase;
        return static_cast<const Phrase *>(nullptr);
    };
    // "Can you please play": polite words count only before a verb. "I want to" can have another one behind it.
    // The start goes first, so that "play Thank You" keeps its title.
    Line kept = line;
    std::optional<Verb> verb;
    while (const Phrase *phrase = next(words.start, false)) {
        if (phrase->verb == Polite)
            continue;
        kept = line;
        verb = phrase->verb;
        if (!phrase->leads)
            break;
    }
    line = kept;
    // At the end one polite word, and before it the verb of some languages.
    const Phrase *last = next(words.end, true);
    if (last && last->verb == Polite)
        last = next(words.end, true);
    if (!last || last->verb == Polite)
        return verb;
    for (const QString &join : words.joins)
        if (line.take(join, true))
            break;
    if (words.wishes.contains(last->words)) {
        untie(line, words);
        for (const QString &one : words.I) // मैं … देखना चाहता हूं
            if (line.take(one, false))
                break;
    }
    return last->verb;
}

QVariantList Ask::answers(const QString &sentence, const QVariantList &apps, const QVariantList &places) const
{
    const QString whole = sentence.simplified().left(200);
    if (const auto found = inTwo(whole, apps, places))
        return *found;
    return inOne(whole, apps, places, false);
}

/// "Turn the radio on" is "turn on the radio", and "open YouTube and play jazz" are two orders.
std::optional<QVariantList> Ask::inTwo(const QString &whole, const QVariantList &apps, const QVariantList &places) const
{
    const auto isOne = [](const QVariantList &found, std::initializer_list<QStringView> does) {
        const QVariantMap first = found.value(0).toMap();
        return std::find(does.begin(), does.end(), first[u"does"_s].toString()) != does.end() && first[u"words"_s].toString().isEmpty();
    };
    for (const Words *words : {&m_words, &m_english}) {
        for (const auto &[before, after] : words->around) {
            Line middle(whole, false, false);
            for (const bool atEnd : {true, false})
                for (const Phrase &phrase : atEnd ? words->end : words->start)
                    if (phrase.verb == Polite && middle.take(phrase.words, atEnd))
                        break;
            if (!middle.take(before, false) || !middle.take(after, true))
                continue;
            // Only for what the TV has: "Put Your Records On" is a song.
            const QVariantList found = inOne(before + u' ' + after + u' ' + middle.said(), apps, places, false);
            if (isOne(found, {u"app", u"radio"}))
                return found;
        }
        if (words->together)
            continue;
        for (const QString &then : words->thens) {
            const qsizetype at = whole.indexOf(then, 0, Qt::CaseInsensitive);
            if (at < 0)
                continue;
            const QString before = whole.left(at), after = whole.mid(at + then.size());
            if (!listen(after, *words).any()) // The app "Radio and music" has one in its name.
                continue;
            const QVariantMap place = inOne(before, apps, places, false).value(0).toMap();
            if (!place[u"sure"_s].toBool())
                continue;
            if (place[u"does"_s] == u"video"_s)
                return inOne(after + u" youtube"_s, apps, places, false);
            if (place[u"id"_s].toString().endsWith(u".radio"_s))
                return inOne(after, apps, places, false);
        }
    }
    return {};
}

/// `first`: somebody said "go to" before it.
QVariantList Ask::inOne(const QString &sentence, const QVariantList &apps, const QVariantList &places, bool first) const
{
    const QString whole = sentence.simplified();
    // An address, as it is: "cbc.ca". Where no space stands between words, only one of Latin letters can be told apart.
    static const QRegularExpression address(u"^(https?://)?[\\w-]+(\\.[\\w-]+)*\\.\\p{L}{2,}(:\\d+)?(/\\S*)?$"_s, QRegularExpression::UseUnicodePropertiesOption | QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression within(u"(https?://)?[a-z0-9-]+(\\.[a-z0-9-]+)*\\.[a-z]{2,}(:\\d+)?(/[!-~]*)?"_s, QRegularExpression::CaseInsensitiveOption);

    // English is understood everywhere, since names and "play" are the same for many. One's own language first.
    Said said = listen(whole, m_words);
    const Words *words = &m_words;
    if (!said.any()) {
        if (Said other = listen(whole, m_english); other.any()) {
            said = other;
            words = &m_english;
        }
    }
    const auto lineOf = [&](const QString &text) { return Line(text, words->together, words->splits); };
    const auto isOf = [](const QVariantList &all, const Line &line, const auto &lineOf) {
        return std::any_of(all.cbegin(), all.cend(), [&](const QVariant &one) { return lineOf(one.toMap().value(u"name"_s).toString()).plain() == line.plain(); });
    };
    const auto oneOf = [](const QStringList &list, Line &line, const QString &instead) {
        return std::any_of(list.cbegin(), list.cend(), [&](const QString &one) { return line.takeOut(one, instead); });
    };
    const auto bare = [&](Line line) { // without an article
        for (const QString &one : words->articles)
            if (line.take(one, false))
                break;
        return line;
    };
    // 去天气: only before a name, YouTube or an address.
    for (const QString &one : words->goTo) {
        Line to = lineOf(whole);
        if (!to.take(one, false))
            continue;
        if (isOf(apps, to, lineOf) || isOf(places, to, lineOf) || words->youTube.contains(to.plain())
            || (words->together ? QRegularExpression(QRegularExpression::anchoredPattern(within.pattern()), within.patternOptions()) : address).match(to.said()).hasMatch())
            return inOne(to.said(), apps, places, true);
    }
    if (said.rest.isEmpty())
        return {};
    const bool open = first || said.has(Open), hear = said.has(Hear), see = said.has(See);

    // An app of that name comes first, such as YouTube Music or draw.io.
    Line topic = said.rest;
    const bool isApp = isOf(apps, topic, lineOf) || isOf(apps, bare(topic), lineOf);
    // "cbc.ca", or "go to cbc.ca", which can also be a name: "open Mr.Robot".
    QString site;
    if (!isApp) {
        QString its;
        if (words->together)
            its = within.match(whole).captured();
        else
            for (QString one : whole.split(u' ')) {
                while (!one.isEmpty() && !one.back().isLetterOrNumber() && one.back() != u'/')
                    one.chop(1);
                if (its.isEmpty() && address.match(one).hasMatch())
                    its = one;
            }
        // Only when all the rest is the order. What stands in the address itself is none: play.google.com
        if (!its.isEmpty() && bare(listen(QString(whole).replace(whole.indexOf(its), its.size(), u' ' + stand + u' '), *words).rest).plain() == stand)
            site = its;
        else if (!said.any() && address.match(whole).hasMatch())
            site = whole;
    }

    // "… on YouTube" says where to look. Without anything else it opens YouTube.
    bool there = false; // "on YouTube", and not only its name
    const auto onYouTube = [&](Line &line, const QString &instead) {
        there = oneOf(words->onYouTube, line, instead);
        return there || oneOf(words->youTube, line, instead) || line.takeOut(u"youtube"_s, instead);
    };
    // 유튜브가: what ties the name to the verb is no title.
    const auto says = [&](const Line &line) {
        return !line.isEmpty() && !words->articles.contains(line.plain()) && !words->joins.contains(line.plain()) && !words->joinsOrTitle.contains(line.plain());
    };
    const bool youTube = !isApp && site.isEmpty() && onYouTube(topic, {});
    Line sought = lineOf(whole);
    std::optional<Verb> order;
    if (youTube) {
        // Its place is kept at first: in "watch on YouTube" the verb is no title.
        onYouTube(sought, stand);
        order = keepTitle(sought, *words);
        const bool atStart = sought.plain().startsWith(stand), atEdge = atStart || sought.plain().endsWith(stand);
        sought.takeOut(stand);
        // 我想在YouTube上看卧虎藏龙: the order only begins behind it. Or "play Frozen please on YouTube".
        if (!sought.isEmpty()) {
            // YouTubeを開いて猫の動画を見せて, 打开YouTube看猫: two orders without a space.
            const bool then = words->together && atStart && std::any_of(words->thens.cbegin(), words->thens.cend(), [&](const QString &one) { return sought.take(one, false); });
            if (!order || then || (words->together && atStart && order == Open)) {
                const auto next = keepTitle(sought, *words);
                order = next ? next : then ? order : next;
            }
            else if (atEdge)
                for (const Phrase &phrase : words->end)
                    if (phrase.verb == Polite && !phrase.maybe && sought.take(phrase.words, true))
                        break;
        }
    } else
        order = keepTitle(sought, *words);
    // Without a verb the sentence stays as it is: "The Voice", "some like it hot".
    // Of "open YouTube now" nothing is left to look for.
    // "Va sur YouTube": the verb is no title, though "sur YouTube" could stand behind one.
    Line only = lineOf(whole);
    const auto its = keepTitle(only, *words);
    const bool goes = youTube && its == Open && (words->youTube.contains(only.plain()) || only.plain() == u"youtube"_s);
    const QString look = !site.isEmpty() ? site : goes || (youTube && !says(topic)) ? QString() : youTube || said.any() ? sought.said() : whole;

    // For names and kinds an article says nothing.
    Line key = topic;
    for (bool more = true; more;)
        more = std::any_of(words->articles.cbegin(), words->articles.cend(), [&](const QString &one) { return key.take(one, false); });
    // What is left of "a jazz station" without the station.
    Line core = key;
    bool beside = false;
    for (const QString &one : words->beside)
        while (core.takeOut(one))
            beside = true;
    const auto kindOf = [](const Line &line, const Words &words) {
        for (auto kind = words.kinds.cbegin(); kind != words.kinds.cend(); ++kind)
            if (kind->contains(line.plain()))
                return kind.key();
        return QString();
    };

    struct Answer { int score; QVariantMap is; };
    QList<Answer> found;
    const auto add = [&](int score, const QString &does, const QString &id, const QString &text, bool sure = false) {
        found << Answer{score, {{u"does"_s, does}, {u"id"_s, id}, {u"words"_s, text}, {u"sure"_s, sure}}};
    };
    const auto has = [&apps](const QString &id) { return std::any_of(apps.cbegin(), apps.cend(), [&](const QVariant &app) { return app.toMap().value(u"id"_s) == id; }); };
    const QString radio = u"io.github.oncrumpet.radio"_s, browser = u"io.github.oncrumpet.browser"_s, market = u"io.github.oncrumpet.market"_s;

    if (youTube) {
        if (has(browser)) {
            // Its first page is opened at once, but words only go there once somebody has seen which.
            add(100, u"video"_s, {}, look, look.isEmpty());
            // "Play something on YouTube", or the song "Hello"? Both are offered. Not of "watch YouTube now".
            const bool rest = !there && (words->beside.contains(sought.plain()) || std::any_of(words->end.cbegin(), words->end.cend(), [&](const Phrase &phrase) { return phrase.verb == Polite && phrase.words == sought.plain(); }));
            if (look.isEmpty() && !goes && order != Open && !first && says(sought) && !rest && (order || there)) {
                found.last().is[u"sure"_s] = false;
                add(90, u"video"_s, {}, sought.said());
            }
        } else if (has(market))
            add(30, u"market"_s, {}, u"YouTube"_s);
    } else if (!site.isEmpty()) {
        if (has(browser)) {
            add(100, u"site"_s, {}, site.startsWith("http"_L1, Qt::CaseInsensitive) ? site : u"https://"_s + site);
            if (site != whole || first) { // Only an address: nothing else is meant.
                add(70, u"video"_s, {}, look);
                add(50, u"web"_s, {}, look);
            }
        }
    } else {
        QString kind = core.isEmpty() ? kindOf(key, *words) : kindOf(core, *words);
        if (kind.isEmpty() && words != &m_english)
            kind = kindOf(core, m_english);
        // 라디오가 듣고 싶어: the radio. But 고양이 is a cat, so the whole word comes first.
        Line loose = key;
        if (untie(loose, *words, 1) && kind.isEmpty()) {
            Line less = loose;
            bool station = false;
            for (const QString &one : words->beside)
                while (less.takeOut(one))
                    station = true;
            const QString its = less.isEmpty() ? kindOf(loose, *words) : kindOf(less, *words);
            if (!its.isEmpty() || (station && less.isEmpty() && hear)) {
                kind = its;
                core = less;
                beside = station;
            }
        }
        const bool news = kind == "news"_L1;
        if (has(radio)) {
            // The news and Christmas are for the eyes as well. For the rest, whoever names it wants to hear it.
            if (!kind.isEmpty())
                add(hear || beside ? 100 : see || news ? 60 : 90, u"radio"_s, kind, {}, !see && (hear || beside));
            else if (core.isEmpty())
                add(100, u"app"_s, radio, {}, hear || open);
        }

        // By name: all of it, or some of its words.
        const auto also = [&](const QString &id) {
            const QStringList mine = words->apps.value(id);
            return mine.contains(key.plain()) || mine.contains(topic.plain()) || mine.contains(loose.plain());
        };
        const auto named = [&](const QVariantList &all, const QString &does, int score, bool atOnce) {
            QStringList some;
            const bool exact = std::any_of(all.cbegin(), all.cend(), [&](const QVariant &one) { return Line(one.toMap().value(u"name"_s).toString(), words->together, words->splits).plain() == key.plain(); });
            for (const QVariant &one : all) {
                const QString id = one.toMap().value(u"id"_s).toString();
                const Line name(one.toMap().value(u"name"_s).toString(), words->together, words->splits);
                if (name.isEmpty())
                    continue;
                if (name.plain() == key.plain() || name.plain() == topic.plain() || (!exact && name.plain() == loose.plain())) {
                    add(score + 10, does, id, {}, atOnce || open);
                    return;
                }
                // "A film" may be anything, but "my pictures" are here.
                if (!exact && also(id)) {
                    add(score + 5, does, id, {}, open || (see && id.endsWith(u".photos"_s)));
                    return;
                }
                bool like;
                if (words->together)
                    like = key.plain().size() >= 2 && (name.plain().contains(key.plain()) || (loose.plain().size() >= 2 && name.plain().contains(loose.plain())) || (open && key.plain().contains(name.plain())));
                else {
                    const QStringList its = name.words(), mine = key.words();
                    // "photo" for "Photos". Short words only as a whole: "TV".
                    const auto isIn = [](const QStringList &list, const QString &word) {
                        return std::any_of(list.cbegin(), list.cend(), [&](const QString &other) { return other == word || (word.size() >= 4 && other.startsWith(word)); });
                    };
                    like = std::all_of(mine.cbegin(), mine.cend(), [&](const QString &word) { return isIn(its, word); })
                        || (open && std::all_of(its.cbegin(), its.cend(), [&](const QString &word) { return mine.contains(word); }));
                }
                if (like)
                    some << id;
            }
            for (const QString &id : some.first(qMin(some.size(), 3)))
                if (!std::any_of(found.cbegin(), found.cend(), [&](const Answer &one) { return one.is[u"id"_s] == id; }))
                    add(score, does, id, {}, open && some.size() == 1);
        };
        named(apps, u"app"_s, 95, true);
        named(places, u"place"_s, 85, false);

        const auto mentions = [&](const QStringList &list) {
            const QStringList mine = key.words();
            return std::any_of(list.cbegin(), list.cend(), [&](const QString &one) {
                return words->together ? key.plain().contains(one) : one.contains(u' ') ? key.plain().startsWith(one + u' ') : mine.contains(one);
            });
        };
        const bool asks = mentions(words->asks) || whole.endsWith(u'?') || whole.endsWith(u'？'), games = mentions(words->games);
        // "Will it rain tomorrow", unless the app is there by its name already.
        const QString weather = u"io.github.oncrumpet.weather"_s;
        if (has(weather) && std::any_of(words->weather.cbegin(), words->weather.cend(), [&](const QString &one) { return words->together ? key.plain().contains(one) : (u' ' + key.plain() + u' ').contains(u' ' + one + u' '); }) && std::none_of(found.cbegin(), found.cend(), [&](const Answer &one) { return one.is[u"id"_s] == weather; }))
            add(asks ? 75 : 69, u"app"_s, weather, {});
        const bool opens = order == Open; // "open Netflix" is no search for videos.
        if (has(browser)) {
            add(asks ? 50 : see || hear || news ? 88 : 70, u"video"_s, {}, look);
            add(asks ? 70 : opens ? 80 : 50, u"web"_s, {}, look);
        }
        if (has(market) && !asks && ((kind.isEmpty() && !core.isEmpty()) || order == Get)) {
            // Market compares names, so every word too many is in the way.
            Line game = games ? key : bare(sought);
            const qsizetype count = game.words().size();
            for (const QString &one : words->games) {
                for (const QString &join : words->joinsOrTitle)
                    game.takeOut(one + join);
                while (game.takeOut(one)) { }
            }
            const QString wanted = game.isEmpty() ? loose.said() : game.said();
            if (games || count <= 3 || order == Get)
                add(order == Get ? 98 : games ? 92 : opens ? 82 : 30, u"market"_s, {}, wanted);
        }
    }

    std::stable_sort(found.begin(), found.end(), [](const Answer &a, const Answer &b) { return a.score > b.score; });
    QVariantList list;
    for (const Answer &one : found.first(qMin(found.size(), 5))) {
        QVariantMap is = one.is;
        if (!list.isEmpty())
            is[u"sure"_s] = false;
        list << is;
    }
    return list;
}

static QString webHostOf(const QString &address)
{
    const QString host = QUrl(QString(address).replace(u"%s"_s, u"x"_s)).host();
    return host.startsWith("www."_L1) ? host.mid(4) : host;
}

QString Ask::searchTemplate() const
{
    // Crumpet Browser's own first choice, as in its src/shared/address.ts.
    const QString usual = u"https://www.google.com/search?q=%s"_s;
    QFile file(m_browser + u"/config.json"_s);
    if (!file.open(QIODevice::ReadOnly))
        return usual;
    const QString chosen = QJsonDocument::fromJson(file.readAll()).object()[u"search"_s].toString();
    return chosen.startsWith("https://"_L1) && chosen.count(u"%s"_s) == 1 && !webHostOf(chosen).isEmpty() ? chosen : usual;
}

/// With "+" for a space: KDE hands an app its address with %20 made a space again, and Crumpet Browser takes one
/// with spaces in it for something to search for.
static QString inAddress(const QString &words)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(words, " ")).replace(u' ', u'+');
}

QString Ask::webAddress(const QString &words) const
{
    return searchTemplate().replace(u"%s"_s, inAddress(words));
}

QString Ask::webHost() const
{
    return webHostOf(searchTemplate());
}

QString Ask::videoAddress(const QString &words) const
{
    const QString start = u"https://www.youtube.com/tv"_s;
    if (words.isEmpty())
        return start;
    // When YouTube is open already and only what follows "#" is new, it may ask who is watching and forget the
    // search. A number that is never the same makes the page load anew. It says nothing about anybody.
    return start + u"?a="_s + QString::number(QRandomGenerator::global()->generate()) + u"#/search?q="_s + inAddress(words);
}
