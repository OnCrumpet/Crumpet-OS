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

/// Traditional Chinese signs of the words in ask/zh.json, each with the simplified one behind it: 電視 is 电视.
static constexpr QStringView traditional =
    u"並并併并來来俬私俱具個个們们倖幸倣仿傘伞備备傢家傷伤優优兒儿內内兩两冊册劇剧動动區区吶呐員员唄呗唸念問问啓启啟启喨亮單单嗎吗國国圖图報报場场壇坛壘垒壜坛壞坏夾夹姊姐媽妈孫孙學学宮宫實实寫写寶宝將将對对"
    u"嶺岭帶带幫帮幹干幾几庫库廠厂廣广後后從从復复愛爱應应懷怀戰战戲戏戶户換换搖摇擊击擾扰斷断昇升時时書书會会東东條条棄弃業业榖谷槍枪樂乐樣样機机檔档檢检檯台權权歲岁毬球氣气沒没溫温滾滚濟济瀏浏灘滩為为無无"
    u"煥焕煩烦熒荧熱热燙烫營营爲为爺爷爾尔牀床現现畢毕畫画癮瘾發发盤盘眾众瞭了碼码禮礼種种穀谷箇个箏筝節节簡简籃篮粵粤紅红級级結结絡络給给統统經经綫线網网線线緣缘緩缓總总繫系續续罈坛罎坛習习翫玩聖圣聞闻聯联"
    u"聲声聽听臺台舊旧華华葯药蒐搜蔴麻薦荐藍蓝藥药蘇苏號号衆众衛卫裏里裝装裡里製制複复見见視视覽览觀观計计訊讯記记訪访設设訴诉証证話话誕诞語语誠诚說说説说誰谁課课調调請请講讲謝谢證证譜谱譟噪譯译變变讓让費费"
    u"貼贴資资賦赋跤交車车軟软載载輕轻轉转轎轿辦办這这連连週周進进遊游過过遙遥遞递適适選选還还鄉乡錦锦錯错錶表鍾钟鎖锁鎗枪鐘钟鑑鉴鑒鉴長长門门閉闭開开間间関关闆板關关陞升陽阳際际隨随隱隐隴陇雙双難难雲云電电"
    u"霧雾靜静響响頁页項项預预頭头頻频類类顯显風风颱台颳刮飛飞飢饥飾饰養养餓饿餵喂饑饥體体髮发鬆松鬧闹魚鱼魷鱿鳳凤麯曲麵面麼么麽么點点齣出"
    u"乾干係系別别刪删噹当尋寻彆别攔拦歐欧當当盃杯繼继腦脑著着質质賽赛錄录録录鏡镜闇暗傳传圍围塊块數数獨独羅罗菓果蘋苹鬥斗螢荧";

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
        if (atEnd && unless.contains(m_plain[m_plain.size() - size - 1])) // 映したい is one verb.
            return false;
        // The ガ of ヨガ is no が.
        if (const QChar first = atEnd ? m_said[m_from[m_plain.size() - size]] : QChar(); atEnd && first >= QChar(0x30a1) && first <= QChar(0x30f6) && u"がをにはので"_s.contains(phrase[0]))
            return false;
        drop(atEnd ? m_plain.size() - size : 0, size);
        trim();
        return true;
    }
    /// As it was written, or nothing if it is not there.
    QString find(const QString &phrase) const
    {
        for (qsizetype at = 0; !phrase.isEmpty() && (at = m_plain.indexOf(phrase, at)) >= 0; ++at) {
            const qsizetype after = at + phrase.size();
            if (m_together || ((!at || m_plain[at - 1] == u' ') && (after == m_plain.size() || m_plain[after] == u' ')))
                return m_said.mid(m_from[at], m_from[after - 1] + 1 - m_from[at]);
        }
        return {};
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
        if (m_together && c >= QChar(0x4e00) && c <= QChar(0x9fff)) {
            static const QHash<QChar, QChar> simplified = [] {
                QHash<QChar, QChar> all;
                for (qsizetype i = 0; i + 1 < traditional.size(); i += 2)
                    all[traditional[i]] = traditional[i + 1];
                return all;
            }();
            c = simplified.value(c, c);
        }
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
static const QString stand = u"qxqxq"_s, titleStand = u"qxtxq"_s;

struct Ask::Said {
    Line rest;          ///< without what only says to do something with it
    QSet<int> verbs;
    bool has(Verb verb) const { return verbs.contains(verb); }
    bool any() const { return has(Open) || has(Hear) || has(See) || has(Want) || has(Get); }
};

Ask::Ask(const QString &folder, const QString &browser, QObject *parent)
    : QObject(parent), m_folder(folder), m_browser(browser), m_words(read(u"en"_s)), m_english(m_words)
{
    readLikely(u"en"_s);
}

void Ask::readLikely(const QString &language)
{
    for (const QString &one : {language, u"en"_s}) {
        QFile file(m_folder + u"/likely/"_s + one + u".txt"_s);
        if (!file.open(QIODevice::ReadOnly))
            continue;
        m_likely = QString::fromUtf8(file.readAll()).trimmed().replace(u'\n', u", "_s).split(u", "_s);
        return;
    }
}

/// Korean signs come apart into their letters by this, so that half a sign finds the whole word.
static QString bare(const QString &text)
{
    static const QRegularExpression accents(u"[\\x{300}-\\x{36F}\\x{653}-\\x{655}]"_s);
    return text.normalized(QString::NormalizationForm_D).toLower().remove(accents).replace(QChar(0x2019), u'\'');
}

QVariantList Ask::likely(const QString &typed, const QStringList &words)
{
    QVariantList found;
    // Behind a digit, or where a new word begins, the digits may be wanted, whose place the words take.
    if (typed.isEmpty() || typed.back().isSpace() || typed.back().isDigit())
        return found;
    // The letter that ends a Korean sign so far may begin the next one: 틀 on the way to 트로트. The first are all of the one kind, the second of the other.
    static const QString ends(u"\u11A8\u11A9\u11AB\u11AE\u11AF\u11B7\u11B8\u11BA\u11BB\u11BC\u11BD\u11BE\u11BF\u11C0\u11C1\u11C2"_s), begins(u"\u1100\u1101\u1102\u1103\u1105\u1106\u1107\u1109\u110A\u110B\u110C\u110E\u110F\u1110\u1111\u1112"_s);
    QSet<QString> have;
    // All of it first, "old f", and then only its last words, "a cooking show with cak".
    for (qsizetype from = 0; from >= 0 && from < typed.size(); from = typed.indexOf(u' ', from) + 1) {
        const QString end = typed.sliced(from), begun = bare(end);
        QString orBegun = begun;
        if (const qsizetype at = begun.isEmpty() ? -1 : ends.indexOf(begun.back()); at >= 0)
            orBegun.back() = begins[at];
        if (begun.size() > 1 && !begun.startsWith(u' '))
            for (const QString &word : words) {
                const QString whole = bare(word);
                if (found.size() >= 12 || whole.size() <= begun.size() || !(whole.startsWith(begun) || whole.startsWith(orBegun)))
                    continue;
                // "old films" and "films" are the same behind "old f".
                if (const QString leads = bare(typed.first(from)) + whole; have.contains(leads))
                    continue;
                else
                    have << leads;
                // The first letter is a capital by itself, and stays one.
                const QString label = end[0].isUpper() ? word[0].toUpper() + word.sliced(1) : word;
                found << QVariantMap{{u"label"_s, label}, {u"text"_s, typed.first(from) + label}};
            }
        if (!typed.sliced(from).contains(u' '))
            break;
    }
    return found;
}

QVariantList Ask::likely(const QString &typed, const QVariantList &apps) const
{
    QStringList words;
    for (const QVariant &app : apps)
        words << app.toMap()[u"name"_s].toString();
    return likely(typed, words + m_likely);
}

void Ask::setLanguage(const QString &language)
{
    m_words = read(language.section(u'_', 0, 0).section(u'-', 0, 0));
    readLikely(language.section(u'_', 0, 0).section(u'-', 0, 0));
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
                found << Phrase{one, verb, verb == Want && polite.contains(one), false, {}, {}};
        for (const QString &one : maybe)
            found << Phrase{one, Polite, false, true, {}, {}};
        const QJsonObject unlessAsWritten = from[u"unless"_s].toObject();
        QHash<QString, QString> unless;
        for (auto one = unlessAsWritten.begin(); one != unlessAsWritten.end(); ++one)
            unless[Line(one.key(), words.together, words.splits).plain()] = Line(one.value().toString(), words.together, false).plain(); // 話 is compared as 话
        const QJsonObject nouns = from[u"nouns"_s].toObject();
        for (Phrase &phrase : found) {
            phrase.unless = unless.value(phrase.words);
            phrase.nounBefore = list(nouns[phrase.words]);
        }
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
        words.around << Around{one[0].toString(), one[1].toString(), one[2].toString(one[0].toString() + u' ' + one[1].toString())};
    for (const auto &[from, to] : {std::pair{u"about"_s, &words.about}, std::pair{u"orders"_s, &words.orders}}) {
        const QJsonObject pages = all[from].toObject();
        for (auto one = pages.begin(); one != pages.end(); ++one)
            (*to)[one.key()] = list(one.value());
    }
    words.changes = list(all[u"changes"_s]);
    words.off = list(all[u"off"_s]);
    words.listens = list(all[u"listens"_s]);
    words.stations = list(all[u"stations"_s]);
    words.youTubeApps = list(all[u"youtubeApps"_s]);
    words.stays = list(all[u"stays"_s]);
    words.sounds = list(all[u"sounds"_s]);
    words.offAtEnd = list(all[u"offAtEnd"_s]);
    words.fillers = list(all[u"fillers"_s]);
    words.fresh = list(all[u"fresh"_s]);
    words.clock = list(all[u"clock"_s]);
    words.sky = list(all[u"sky"_s]);
    words.live = list(all[u"live"_s]);
    words.mine = list(all[u"mine"_s]);
    words.anyGame = list(all[u"anyGame"_s]);
    words.appWords = list(all[u"appWords"_s]);
    words.gets = list(all[u"gets"_s]);
    words.installs = list(all[u"installs"_s]);
    words.searches = list(all[u"searches"_s]);
    words.keeps = list(all[u"keeps"_s]);
    words.media = list(all[u"media"_s]);
    words.how = list(all[u"how"_s]);
    words.match = list(all[u"match"_s]);
    words.anyApp = list(all[u"anyApp"_s]);
    words.videos = list(all[u"videos"_s]);
    words.toPlay = list(all[u"toPlay"_s]);
    words.gameNames = list(all[u"gameNames"_s]);
    words.phones = list(all[u"phones"_s]);
    words.shares = list(all[u"shares"_s]);
    words.fromPhone = list(all[u"fromPhone"_s]);
    words.recorded = list(all[u"recorded"_s]);
    words.removes = list(all[u"removes"_s]);
    words.onWeb = list(all[u"onWeb"_s]);
    words.game = all[u"game"_s].toString();
    const QJsonObject other = all[u"apps"_s].toObject();
    for (auto one = other.begin(); one != other.end(); ++one)
        words.others[u"io.github.oncrumpet."_s + one.key()] = list(one.value());
    const QJsonObject pages = all[u"places"_s].toObject();
    for (auto one = pages.begin(); one != pages.end(); ++one)
        words.others[one.key()] = list(one.value());
    words.after = list(all[u"after"_s]);
    words.little = list(all[u"little"_s]);
    words.titles = list(all[u"titles"_s]);
    words.titlesAlone = list(all[u"titlesAlone"_s]);
    words.timers = list(all[u"timers"_s]);
    words.plays = list(all[u"plays"_s]);
    words.channels = list(all[u"channels"_s]);
    words.programs = list(all[u"programs"_s]);
    words.youTubeMusic = list(all[u"youtubeMusic"_s]);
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

/// 노을, the red evening sky, ends like a word with 을 behind it.
static bool ownEnd(const auto &line, const auto &words)
{
    return std::any_of(words.keeps.cbegin(), words.keeps.cend(), [&](const QString &one) { return line.plain().endsWith(one); });
}

/// 재즈가 or 게임이: the last sign can tie the word to its verb. 가 follows an open syllable and 이 a closed one, so
/// 음악가, a musician, is no 음악 with 가. But 고양이 is a cat: `least` signs have to be left.
static bool untie(auto &line, const auto &words, qsizetype least = 4)
{
    if (ownEnd(line, words))
        return false;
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

/// "Spiele für Kinder" are games, and "Liga italiana" is a league, though both begin like an order.
static bool isNoun(const auto &line, const auto &phrase)
{
    return std::any_of(phrase.nounBefore.cbegin(), phrase.nounBefore.cend(), [&](const QString &one) { return (line.plain() + u' ').startsWith(phrase.words + u' ' + one + u' '); });
}

Ask::Said Ask::listen(const QString &sentence, const Words &words) const
{
    Said said{Line(sentence, words.together, words.splits), {}};
    for (bool more = true; more;) {
        more = false;
        for (const bool atEnd : {false, true})
            for (const Phrase &phrase : atEnd ? words.end : words.start)
                if ((atEnd || !isNoun(said.rest, phrase)) && said.rest.take(phrase.words, atEnd, phrase.unless)) {
                    said.verbs << phrase.verb;
                    more = true;
                    // ジャズ を 流して: the を goes with the verb.
                    if (atEnd && !ownEnd(said.rest, words))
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
            if (!phrase.maybe && (atEnd || !isNoun(line, phrase)) && line.take(phrase.words, atEnd, phrase.unless))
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
    const QString first = line.words().value(0); // behind "can you please"
    line = kept;
    if (verb) // "Spiel bitte mal …"
        while (std::any_of(words.after.cbegin(), words.after.cend(), [&](const QString &one) { return line.take(one, false); })) { }
    // "Was soll ich heute schauen" and "how do they fly" are questions, up to their last word.
    // But "kya hua tera wada bajao" ends with an order, one that could stand at the start as well.
    const bool ordered = std::any_of(words.end.cbegin(), words.end.cend(), [&](const Phrase &phrase) {
        return (phrase.verb == Hear || phrase.verb == See) && line.plain().endsWith(u' ' + phrase.words) && std::any_of(words.start.cbegin(), words.start.cend(), [&](const Phrase &one) { return one.words == phrase.words; });
    });
    if (!verb && !words.together && !(ordered && !words.joins.isEmpty()) && words.asks.contains(first))
        return verb;
    // At the end one polite word, and before it the verb of some languages.
    const Phrase *last = next(words.end, true);
    if (last && last->verb == Polite)
        last = next(words.end, true);
    if (!last || last->verb == Polite)
        return verb;
    if (!verb && !words.together && std::any_of(words.how.cbegin(), words.how.cend(), [&](const QString &one) { return line.plain().endsWith(u' ' + one); })) { // नेटफ्लिक्स कैसे चलाएं
        line = kept;
        return verb;
    }
    for (const QString &join : words.joins)
        if (!ownEnd(line, words) && line.take(join, true))
            break;
    while (!verb && std::any_of(words.after.cbegin(), words.after.cend(), [&](const QString &one) { return line.take(one, false); })) { } // प्लीज … दिखाओ
    if (words.wishes.contains(last->words)) {
        untie(line, words);
        for (const QString &one : words.I) // मैं … देखना चाहता हूं
            if (line.take(one, false))
                break;
    }
    return last->verb;
}

static bool isHere(const QVariantList &found) // an app, a page or the radio, and no search
{
    const QVariantMap first = found.value(0).toMap();
    return QStringList{u"app"_s, u"place"_s, u"radio"_s}.contains(first[u"does"_s].toString());
}

static QVariantList unsure(QVariantList found)
{
    for (QVariant &one : found) {
        QVariantMap is = one.toMap();
        is[u"sure"_s] = false;
        one = is;
    }
    return found;
}

QVariantList Ask::answers(const QString &sentence, const QVariantList &apps, const QVariantList &places) const
{
    const QString whole = sentence.simplified().left(200);
    // A title that everybody knows, and that would be read as something else: "Squid Game", "Watch Dogs".
    for (const Words *words : {&m_words, &m_english})
        for (const QString &title : words->titles + words->titlesAlone) {
            Line line(whole, words->together, words->splits);
            const QString its = line.find(title);
            // 放轻松 is a song, and 放轻松的音乐 relaxing music to play.
            if (words->titlesAlone.contains(title) && !its.isEmpty()) {
                Line rest = line;
                rest.takeOut(title, titleStand);
                if (listen(rest.said(), *words).rest.plain() != titleStand)
                    continue;
            }
            // まんが, comics, and アンパンマンが, a name with が behind it.
            const bool kana = words->together && title.size() < 4 && title[0] >= QChar(0x3041) && title[0] <= QChar(0x3096);
            if (its.isEmpty() || (kana && !line.plain().startsWith(title)))
                continue;
            // "Hey Google, play jazz" is not about Google Play.
            Line less = line;
            while (std::any_of(words->start.cbegin(), words->start.cend(), [&](const Phrase &phrase) { return phrase.verb == Polite && less.take(phrase.words, false); })) { }
            if (!line.plain().startsWith(title) && less.find(title).isEmpty())
                continue;
            // An app that is called like that is opened, and an address stays whole.
            const auto isIt = [&](const QVariant &one) { return Line(one.toMap()[u"name"_s].toString(), words->together, words->splits).plain() == title; };
            const qsizetype at = whole.indexOf(its), behind = at + its.size();
            const auto inWord = [&](qsizetype i, qsizetype next) {
                return i >= 0 && next >= 0 && i < whole.size() && next < whole.size() && u"./_-@:"_s.contains(whole[i]) && whole[next].isLetterOrNumber();
            };
            if (std::any_of(apps.cbegin(), apps.cend(), isIt) || inWord(at - 1, at - 2) || inWord(behind, behind + 1))
                continue;
            line.takeOut(title, titleStand);
            // With the spaces that stood there, and no others: 正能量视频.
            const bool spaceBefore = at > 0 && whole[at - 1] == u' ', spaceBehind = behind < whole.size() && whole[behind] == u' ';
            const QRegularExpression stood(u" ?"_s + titleStand + u" ?"_s);
            const QString back = (spaceBefore ? u" "_s : QString()) + QString(its).replace(u'\\', u"\\\\"_s) + (spaceBehind ? u" "_s : QString());
            QVariantList found = untitled(line.said(), apps, places);
            for (QVariant &one : found) {
                QVariantMap is = one.toMap();
                is[u"words"_s] = is[u"exact"_s].toBool() ? whole : is[u"words"_s].toString().replace(stood, back).trimmed();
                one = is;
            }
            return found;
        }
    return untitled(whole, apps, places);
}

QVariantList Ask::untitled(const QString &whole, const QVariantList &apps, const QVariantList &places) const
{
    if (const auto found = inTwo(whole, apps, places))
        return *found;
    return inOne(whole, apps, places, whole);
}

/// "Turn the radio on" is "turn on the radio". And there "on" is not where to look: "turn on YouTube".
QString Ask::turned(const QString &sentence, const Words &words)
{
    for (const auto &[before, after, order] : words.around) {
        Line middle(sentence, words.together, words.splits);
        const auto polite = [&](const QList<Phrase> &list, bool atEnd) {
            while (std::any_of(list.cbegin(), list.cend(), [&](const Phrase &phrase) { return phrase.verb == Polite && middle.take(phrase.words, atEnd); })) { }
        };
        polite(words.end, true);
        if (!middle.take(before, false)) { // "Can we have … on" is polite itself.
            polite(words.start, false);
            if (!middle.take(before, false))
                continue;
        }
        if (Line rest = middle; rest.take(after, false)) { // "put on ON"
            for (const Phrase &phrase : words.start)
                if (phrase.verb == Open && words.youTube.contains(rest.plain()))
                    return phrase.words + u' ' + rest.said();
            return sentence;
        }
        QString where;
        for (const QString &one : words.youTube)
            if (where.isEmpty() && middle.take(after + u' ' + one, true)) // "put Frozen on YouTube"
                where = u' ' + after + u' ' + one;
        if (where.isEmpty() && !middle.take(after, true))
            continue;
        if (words.together) // 把电视打开 is 打开电视.
            return after + middle.said();
        return turned(order + u' ' + middle.said(), words) + where;
    }
    return sentence;
}

/// "Open YouTube and play jazz" are two orders.
std::optional<QVariantList> Ask::inTwo(const QString &whole, const QVariantList &apps, const QVariantList &places) const
{
    for (const Words *words : m_words.around.isEmpty() || m_words.together ? QList{&m_words, &m_english} : QList{&m_words}) {
        if (const QString other = turned(whole, *words); other != whole)
            return inOne(other, apps, places, whole);
        const auto second = [&](const QVariantList &place, const QString &after) {
            const QString id = place.value(0).toMap()[u"id"_s].toString();
            QVariantList found = inOne(after, apps, places, after);
            if (id.endsWith(u".radio"_s))
                return found;
            // "Open the market and find Minecraft"
            for (qsizetype i = 1; id.endsWith(u".market"_s) && i < found.size(); ++i)
                if (found[i].toMap()[u"does"_s] == u"market"_s)
                    found.move(i, 0);
            return unsure(found);
        };
        if (words->together) {
            const Line line(whole, true, false);
            const QString &plain = line.plain();
            if (std::any_of(words->youTube.cbegin(), words->youTube.cend(), [&](const QString &one) { return plain.contains(one); }))
                continue; // inOne does that
            const auto split = [&](const QString &before, const QString &after, bool known) -> std::optional<QVariantList> {
                if (before.isEmpty() || after.isEmpty() || !listen(after, *words).any())
                    return {};
                const QVariantList place = inOne(before, apps, places, before);
                if (!isHere(place) && (known || before.size() < 2))
                    return {};
                return second(place, line.find(after));
            };
            for (const QString &then : words->thens) // ラジオをつけてジャズを流して
                if (const qsizetype at = plain.indexOf(then); at > 0)
                    if (const auto found = split(plain.left(at), plain.mid(at + then.size()), then.size() < 2))
                        return found;
            for (const Phrase &opens : words->start) { // 打开电视看新闻
                if (opens.verb != Open || !plain.startsWith(opens.words))
                    continue;
                for (qsizetype at = opens.words.size() + 1; at < qMin(plain.size(), opens.words.size() + 8); ++at)
                    for (const Phrase &next : words->start)
                        if (next.verb != Polite && next.verb != Open && plain.mid(at).startsWith(next.words))
                            if (const auto found = split(plain.mid(opens.words.size(), at - opens.words.size()), plain.mid(at), next.verb == Want && next.words.size() < 2))
                                return found;
                break;
            }
            continue;
        }
        for (const QString &then : words->thens)
            for (qsizetype at = 0; (at = whole.indexOf(then, at, Qt::CaseInsensitive)) >= 0; ++at) {
                const QString before = turned(whole.left(at), *words), after = whole.mid(at + then.size());
                const Said one = listen(before, *words);
                // "Play jazz and turn it up": the first comes first, and Settings is beside it. "Tom and Jerry and turn it up" is not over yet.
                const bool last = std::none_of(words->thens.cbegin(), words->thens.cend(), [&](const QString &more) { return after.contains(more, Qt::CaseInsensitive); });
                // "Fire and Rain" is a song, and in "Speed and Sound" nobody asks for anything either.
                const QString other = Line(after, false, words->splits).plain();
                const bool ordered = listen(after, *words).any() || other.contains(u' ') || words->orders.value(u"sound"_s).contains(other);
                const bool timed = listen(after, *words).any() || std::any_of(words->timers.cbegin(), words->timers.cend(), [&](const QString &one) { return !Line(after, false, words->splits).find(one).isEmpty(); });
                const auto beside = [&](const QVariantMap &answer) { return (ordered && answer[u"id"_s] == u"sound"_s) || (timed && answer[u"id"_s].toString().endsWith(u".weather"_s)); };
                if (const QVariantMap next = last ? inOne(after, apps, places, after).value(0).toMap() : QVariantMap(); one.any() && beside(next)) {
                    QVariantList found = unsure(inOne(before, apps, places, before));
                    if (found.value(0).toMap()[u"id"_s] == next[u"id"_s]) // "Open the weather and set a timer": one app has both.
                        return found;
                    found.removeAll(next);
                    found.insert(qMin(qsizetype(1), found.size()), unsure({next}).value(0));
                    return found.first(qMin(qsizetype(5), found.size()));
                }
                // "Turn it down and play some calm music"
                if (const QVariantMap first = last && listen(after, *words).any() ? inOne(before, apps, places, before).value(0).toMap() : QVariantMap(); first[u"id"_s] == u"sound"_s) {
                    QVariantList found = unsure(inOne(after, apps, places, after));
                    found.prepend(unsure({first}).value(0));
                    return found.first(qMin(qsizetype(5), found.size()));
                }
                const bool opens = one.has(Open) || one.has(Hear) || then.trimmed().size() > 4 || words->youTube.contains(Line(before, false, words->splits).plain()); // यूट्यूब खोलकर: the verb is in it
                if (!opens || one.rest.words().size() > 4 || !listen(after, *words).any())
                    continue;
                const QVariantList place = inOne(before, apps, places, before);
                const QVariantMap is = place.value(0).toMap();
                if (is[u"does"_s] == u"video"_s && is[u"words"_s].toString().isEmpty())
                    return inOne(after + u" youtube"_s, apps, places, after);
                // "Set a timer for 10 minutes and play jazz": there is only the timer to open.
                if (is[u"id"_s].toString().endsWith(u".weather"_s) && std::any_of(before.cbegin(), before.cend(), [](QChar c) { return c.isDigit(); }))
                    return place;
                if (isHere(place) || one.has(Open))
                    return second(place, after);
            }
    }
    return {};
}

/// `typed` is the whole sentence. `first`: somebody said "go to" before it.
QVariantList Ask::inOne(const QString &sentence, const QVariantList &apps, const QVariantList &places, const QString &typed, bool first) const
{
    const QString whole = sentence.simplified();
    // An address, as it is: "cbc.ca". Where no space stands between words, only one of Latin letters can be told apart.
    static const QRegularExpression address(u"^(https?://)?[\\w-]+(\\.[\\w-]+)*\\.\\p{L}{2,}(:\\d+)?(/\\S*)?$"_s, QRegularExpression::UseUnicodePropertiesOption | QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression within(u"(https?://)?[a-z0-9-]+(\\.[a-z0-9-]+)*\\.[a-z]{2,}(:\\d+)?(/[!-~]*)?"_s, QRegularExpression::CaseInsensitiveOption);

    // English is understood everywhere, since names and "play" are the same for many. One's own language first.
    Said said = listen(whole, m_words);
    const Words *words = &m_words;
    const auto isOther = [&](const Line &line) { return std::any_of(words->others.cbegin(), words->others.cend(), [&](const QStringList &names) { return names.contains(line.plain()); }); };
    if (const Line all(whole, words->together, words->splits); isOther(all))
        said = {all, {}}; // "Play store"
    else if (!said.any()) {
        // "Show da Ivete" is a show, and no order.
        const auto own = [&](const QString &text) {
            const QString begins = Line(text, m_words.together, m_words.splits).words().value(0);
            return m_words.little.contains(begins) || m_words.articles.contains(begins);
        };
        if (Said other = listen(whole, m_english); other.any() && !own(other.rest.said())) {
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
    const auto without = [](const Line &line, const QStringList &list) {
        Line less = line;
        for (auto one = list.crbegin(); one != list.crend(); ++one) // "The settings app": the shorter ones first, and one stays.
            for (Line next = less; next.takeOut(*one) && !next.isEmpty(); )
                less = next;
        return less;
    };
    // "de voiture" of "jeux de voiture"
    const auto trimmed = [&](Line line) {
        while (std::any_of(words->little.cbegin(), words->little.cend(), [&](const QString &one) { return line.take(one, false) || line.take(one, true); })) { }
        return line;
    };
    // 去天气: only before a name, YouTube or an address.
    for (const QString &one : words->goTo) {
        Line to = lineOf(whole);
        if (!to.take(one, false))
            continue;
        if (isOther(to) || isOf(apps, to, lineOf) || isOf(places, to, lineOf) || words->youTube.contains(to.plain())
            || (words->together ? QRegularExpression(QRegularExpression::anchoredPattern(within.pattern()), within.patternOptions()) : address).match(to.said()).hasMatch())
            return inOne(to.said(), apps, places, typed, true);
    }
    if (!words->together && std::any_of(words->how.cbegin(), words->how.cend(), [&](const QString &one) { return said.rest.plain().endsWith(u' ' + one); })) // नेटफ्लिक्स कैसे चलाएं
        said = {lineOf(whole), {}};
    // "What to watch" is a question, and no order to show "what". But recipes can be searched for.
    if (words->asks.contains(said.rest.plain()) && std::none_of(words->searches.cbegin(), words->searches.cend(), [&](const QString &one) { return lineOf(whole).take(one, false); }))
        said = {lineOf(whole), {}};
    if (said.rest.isEmpty())
        return {};
    const bool open = first || said.has(Open), hear = said.has(Hear), see = said.has(See);

    // An app of that name comes first, such as YouTube Music or draw.io.
    Line topic = said.rest;
    // YouTube Music has other names than its own, too.
    if (words->youTubeMusic.contains(bare(without(topic, words->programs)).plain()) && isOf(apps, lineOf(u"YouTube Music"_s), lineOf))
        topic = said.rest = lineOf(u"YouTube Music"_s);
    const bool isApp = isOf(apps, topic, lineOf) || isOf(apps, bare(topic), lineOf);
    // "cbc.ca", or "go to cbc.ca", which can also be a name: "open Mr.Robot".
    QString site;
    if (!isApp) {
        QString its;
        if (words->together)
            its = within.match(whole).captured();
        else
            for (QString one : whole.split(u' ', Qt::SkipEmptyParts)) {
                while (!one.isEmpty() && !one.back().isLetterOrNumber() && one.back() != u'/')
                    one.chop(1);
                if (its.isEmpty() && address.match(one).hasMatch())
                    its = one;
            }
        // Only when all the rest is the order. What stands in the address itself is none: play.google.com
        // Between signs without spaces an address in Latin letters stands out by itself.
        const auto left = [&] { return trimmed(bare(without(listen(QString(whole).replace(whole.indexOf(its), its.size(), u' ' + stand + u' '), *words).rest, words->programs))).plain(); };
        if (!its.isEmpty() && (words->together || left() == stand))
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
            } else if (atEdge) {
                if (atStart && order == Want) // "Search YouTube for cats"
                    for (const QString &one : words->little)
                        if (sought.take(one, false))
                            break;
                for (const Phrase &phrase : words->end)
                    if (phrase.verb == Polite && !phrase.maybe && sought.take(phrase.words, true))
                        break;
            }
        }
    } else if (said.any())
        order = keepTitle(sought, *words);
    // Without a verb the sentence stays as it is: "The Voice", "some like it hot".
    // Of "open YouTube now" nothing is left to look for.
    // "Va sur YouTube": the verb is no title, though "sur YouTube" could stand behind one.
    Line only = lineOf(whole);
    const auto its = keepTitle(only, *words);
    const bool goes = youTube && its == Open && (words->youTube.contains(only.plain()) || only.plain() == u"youtube"_s);
    const auto nearly = [&](const QStringList &list) { // where a word begins like one of these, and the short ones as they are
        const QString plain = lineOf(whole).plain(), all = u' ' + plain + u' ';
        return std::any_of(list.cbegin(), list.cend(), [&](const QString &one) { return words->together ? plain.contains(one) : all.contains(one.size() < 4 ? u' ' + one + u' ' : u' ' + one); });
    };
    // Words that say nothing about what is looked for: orders, politeness, "today", "too", "the TV".
    const QString spaced = u' ' + lineOf(whole).plain() + u' ';
    const auto mark = [&](QList<bool> &marked, const QStringList &list, bool begins) {
        for (const QString &one : list) {
            const bool begin = begins && !words->together && one.size() >= 4;
            const QString its = words->together ? one : u' ' + one + (begin ? QString() : u" "_s);
            for (qsizetype at = 0; !one.isEmpty() && (at = spaced.indexOf(its, at)) >= 0; ++at) {
                qsizetype i = words->together ? at : at + 1, end = i + one.size();
                while (begin && spaced[end] != u' ')
                    ++end;
                for (; i < end; ++i)
                    marked[i] = true;
            }
        }
    };
    const QList<bool> known = [&] {
        QList<bool> marked(spaced.size());
        QStringList verbs;
        for (const auto *list : {&words->start, &words->end})
            for (const Phrase &phrase : *list)
                verbs << phrase.words;
        mark(marked, verbs, false);
        for (const QStringList *list : {&words->fillers, &words->articles, &words->little, &words->after, &words->joins, &words->joinsOrTitle, &words->off, &words->offAtEnd})
            mark(marked, *list, false);
        return marked;
    }();
    // Is all of it said with these, or with words that begin like them? "The internet is slow", and not "slow cooker recipes".
    const auto beyond = [&](std::initializer_list<const QStringList *> lists, std::initializer_list<const QStringList *> beginnings) { // how many words are not; signs, where no spaces stand
        QList<bool> marked = known;
        for (const QStringList *list : lists)
            mark(marked, *list, false);
        for (const QStringList *list : beginnings)
            mark(marked, *list, true);
        int others = 0;
        bool counted = false;
        for (qsizetype i = 0; i < spaced.size(); ++i) {
            if (spaced[i] == u' ' || words->together)
                counted = false;
            if (spaced[i] != u' ' && !marked[i] && !spaced[i].isDigit() && !counted) {
                ++others;
                counted = true;
            }
        }
        return others;
    };
    const auto saysOnly = [&](std::initializer_list<const QStringList *> lists, std::initializer_list<const QStringList *> beginnings = {}) { return !beyond(lists, beginnings); };
    const auto mentions = [&](const QStringList &list) {
        const QString plain = lineOf(whole).plain(), all = u' ' + plain + u' ';
        return std::any_of(list.cbegin(), list.cend(), [&](const QString &one) { return words->together ? plain.contains(one) : all.contains(u' ' + one + u' '); });
    };
    const bool how = mentions(words->how); // "How do I connect my phone to the TV"
    // "Mach das Radio aus" opens nothing.
    const bool offAtEnd = [&] { // "Musik aus", and not "Musik aus den 80ern"
        Line line = lineOf(whole);
        while (std::any_of(words->end.cbegin(), words->end.cend(), [&](const Phrase &phrase) { return phrase.verb == Polite && line.take(phrase.words, true); })) { }
        return std::any_of(words->offAtEnd.cbegin(), words->offAtEnd.cend(), [&](const QString &one) { return line.take(one, true); });
    }();
    const bool off = offAtEnd || std::any_of(words->off.cbegin(), words->off.cend(), [&](const QString &one) { return !lineOf(whole).find(one).isEmpty(); });
    const bool isOff = off && (words->off.contains(sought.plain()) || words->offAtEnd.contains(sought.plain()));
    // "YouTube is not working", "how do I watch YouTube on the TV": this is about YouTube, and nothing to look for there.
    const bool aboutYouTube = youTube && says(topic) && !off && !(there && order) && (how || nearly(words->changes) || mentions(words->installs))
        && saysOnly({&words->youTube, &words->onYouTube, &words->youTubeApps, &words->how, &words->asks, &words->installs, &words->programs, &words->channels}, {&words->changes});
    // YouTube Kids is an app of its own.
    const bool product = youTube && !there && (words->youTubeApps.contains(bare(sought).plain()) || m_english.youTubeApps.contains(bare(sought).plain()));
    const QString look = !site.isEmpty() ? site : goes || (youTube && isOff) || (youTube && !says(topic)) ? QString() : youTube || (said.any() && !(how && order == Get)) ? sought.said() : whole; // "How to install" is one question.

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
    if (!core.isEmpty())
        core = trimmed(beside ? without(core, words->programs) : core);
    if (beside && words->programs.contains(core.plain())) // "the music app"
        core.takeOut(core.plain());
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
        const QStringList blocks = words->orders.value(u"children"_s);
        if (nearly(blocks) && std::any_of(places.cbegin(), places.cend(), [](const QVariant &place) { return place.toMap()[u"id"_s] == u"children"_s; }))
            add(saysOnly({&words->youTube, &words->onYouTube, &words->programs, &words->media, &words->how, &words->asks}, {&blocks, &words->changes}) ? 120 : 45, u"place"_s, u"children"_s, {}); // "Block YouTube"
        if (aboutYouTube) {
            if (mentions(words->others.value(u"system"_s)) && std::any_of(places.cbegin(), places.cend(), [](const QVariant &place) { return place.toMap()[u"id"_s] == u"system"_s; }))
                add(110, u"place"_s, u"system"_s, {}); // "Update YouTube"
            if (has(browser)) {
                add(100, u"web"_s, {}, whole);
                add(95, u"video"_s, {}, whole);
                add(90, u"video"_s, {}, {});
            }
        } else if (has(browser)) {
            // Its first page is opened at once, but words only go there once somebody has seen which.
            add(100, u"video"_s, {}, look, look.isEmpty());
            if (!look.isEmpty() && !there && (!order || order == Open || product)) // "YouTube Kids"
                add(product ? 105 : 90, u"video"_s, {}, (order ? said.rest : lineOf(whole)).said());
            // "Play something on YouTube", or the song "Hello"? Both are offered. Not of "watch YouTube now".
            const bool rest = !there && (words->beside.contains(sought.plain()) || std::any_of(words->end.cbegin(), words->end.cend(), [&](const Phrase &phrase) { return phrase.verb == Polite && phrase.words == sought.plain(); }));
            if (look.isEmpty() && !goes && order != Open && !first && says(sought) && !rest && (order || there)) {
                found.last().is[u"sure"_s] = false;
                add(90, u"video"_s, {}, sought.said());
            }
        }
        if (has(market) && !aboutYouTube && (!has(browser) || (!look.isEmpty() && !there && (order == Get || order == Open)))) // "Install YouTube Kids"
            add(order == Get || (product && order == Open) ? 110 : 30, u"market"_s, {}, look.isEmpty() ? u"YouTube"_s : u"YouTube "_s + (product ? bare(sought).said() : look));
        else if (has(market) && product)
            add(102, u"market"_s, {}, u"YouTube "_s + bare(sought).said());
    } else if (!site.isEmpty()) {
        if (has(browser)) {
            add(100, u"site"_s, {}, site.startsWith("http"_L1, Qt::CaseInsensitive) ? site : u"https://"_s + site);
            if (site != whole || first) { // Only an address: nothing else is meant.
                add(70, u"video"_s, {}, look);
                add(50, u"web"_s, {}, look);
            }
        }
    } else {
        QString kind = kindOf(key, *words); // 老歌 before 歌 is taken out of it
        if (kind.isEmpty())
            kind = kindOf(core, *words);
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
        const QStringList sender = words->others.value(radio);
        if (kind.isEmpty()) // "Today's news", "live news"
            if (const QStringList names = words->kinds.value(u"news"_s); mentions(names) && saysOnly({&names, &words->fresh, &words->beside, &sender})) {
                kind = u"news"_s;
                beside = mentions(sender);
            }
        const bool news = kind == "news"_L1;
        // "Play Let's Dance": what is left begins like an order itself, so it is a title.
        const bool titled = [&] {
            for (const Phrase &phrase : words->start)
                if (Line line = sought; phrase.verb != Polite && line.take(phrase.words, false, phrase.unless))
                    return true;
            return false;
        }();
        if (has(radio)) {
            // The news and Christmas are for the eyes as well. For the rest, whoever names it wants to hear it.
            if (!kind.isEmpty())
                add(titled ? 60 : news ? (beside || nearly(words->listens) ? 100 : hear ? 86 : 60) : hear || beside ? 100 : see ? 60 : 90, u"radio"_s, kind, {},
                    !see && !titled && (news ? nearly(words->others.value(radio)) : hear || beside)); // On a TV "put on the news" can be Live TV as well.
            else if (core.isEmpty())
                add(100, u"app"_s, radio, {}, (hear || open) && !titled);
        }

        // By name: all of it, or some of its words. "The weather app" is the weather.
        const Line thing = trimmed(bare(without(bare(key), words->programs)));
        // 設定画面 is the settings, and not 画面 beside the word "settings".
        const bool known = std::any_of(words->others.cbegin(), words->others.cend(), [&](const QStringList &other) { return other.contains(key.plain()) || other.contains(topic.plain()); });
        const auto also = [&](const QString &id) {
            const QStringList mine = words->others.value(id);
            const auto is = [&](const Line &line) { return mine.contains(line.plain()); };
            if (is(key) || is(topic))
                return true;
            return !known && (is(loose) || is(thing));
        };
        const auto named = [&](const QVariantList &all, const QString &does, int score, bool atOnce) {
            QList<std::pair<QString, bool>> some; // and if that is all that was said
            const bool exact = std::any_of(all.cbegin(), all.cend(), [&](const QVariant &one) { return lineOf(one.toMap().value(u"name"_s).toString()).plain() == key.plain(); });
            for (const QVariant &one : all) {
                const QString id = one.toMap().value(u"id"_s).toString();
                const Line name = lineOf(one.toMap().value(u"name"_s).toString());
                if (name.isEmpty())
                    continue;
                // "The Help" is a film, and "Help!" a song.
                const bool help = id == u"help"_s || id.endsWith(u".help"_s), article = key.plain() != topic.plain();
                const bool title = ((see || hear) && (help || (id.endsWith(u".backup"_s) && !article))) || (help && article && !open) || (hear && id.endsWith(u".photos"_s));
                // "Super Tux Kart"
                const bool apart = key.plain().size() >= 6 && QString(name.plain()).remove(u' ') == QString(key.plain()).remove(u' ');
                if (name.plain() == key.plain() || name.plain() == topic.plain() || (!exact && apart) || (!exact && !known && (name.plain() == loose.plain() || name.plain() == thing.plain()))) {
                    const bool any = id.endsWith(u".films"_s) && (open ? topic.words().value(0) == u"un"_s : lineOf(whole).plain() != name.plain()) && !mentions(words->mine); // "I want to see a film" can be one on the web. In Italian "film" is one or many: "avvia un film".
                    add(title ? 60 : score + 10, does, id, {}, !title && !any && order != Get && (atOnce || open));
                    return;
                }
                // "A film" may be anything, but "my pictures" are here.
                if (!exact && also(id)) {
                    if (std::any_of(found.cbegin(), found.cend(), [&](const Answer &one) { return one.is[u"id"_s] == id && one.is[u"does"_s] == does; }))
                        continue;
                    add(title ? 60 : score + 5, does, id, {}, (open && !(id.endsWith(u".films"_s) && !mentions(words->mine) && !mentions(words->programs))) || (see && id.endsWith(u".photos"_s)));
                    return;
                }
                bool like, more = false;
                if (words->together) {
                    like = key.plain().size() >= 2 && (name.plain().contains(key.plain()) || (loose.plain().size() >= 2 && name.plain().contains(loose.plain())));
                    more = !like && open && key.plain().contains(name.plain());
                } else {
                    const QStringList its = name.words(), mine = key.words();
                    // "photo" for "Photos". Short words only as a whole: "TV".
                    const auto isIn = [](const QStringList &list, const QString &word) {
                        return std::any_of(list.cbegin(), list.cend(), [&](const QString &other) { return other == word || (word.size() >= 4 && other.startsWith(word)); });
                    };
                    like = std::all_of(mine.cbegin(), mine.cend(), [&](const QString &word) { return isIn(its, word); });
                    more = !like && open && std::all_of(its.cbegin(), its.cend(), [&](const QString &word) { return mine.contains(word); });
                }
                if (like || more)
                    some << std::pair{id, like};
            }
            for (const auto &[id, only] : some.first(qMin(some.size(), 3)))
                if (std::none_of(found.cbegin(), found.cend(), [&, id = id](const Answer &one) { return one.is[u"id"_s] == id && one.is[u"does"_s] == does; }))
                    add(only ? score : 72, does, id, {}, open && only && some.size() == 1); // "Open photos of cats" are not the ones here.
        };
        named(apps, u"app"_s, 95, true);
        named(places, u"place"_s, 85, false);

        const bool asksSomething = how || mentions(words->asks) || whole.endsWith(u'?') || whole.endsWith(u'？');
        // "Connect to wifi", "make it louder": pages and apps by what they are about.
        for (const bool whole : {true, false}) {
            const auto &all = whole ? words->orders : words->about;
            for (auto one = all.cbegin(); one != all.cend(); ++one) {
                const QString app = u"io.github.oncrumpet."_s + one.key(); // Help is both.
                const bool page = !has(app) && std::any_of(places.cbegin(), places.cend(), [&](const QVariant &place) { return place.toMap()[u"id"_s] == one.key(); });
                const QString id = page ? one.key() : app, does = page ? u"place"_s : u"app"_s;
                if ((!page && !has(id)) || !nearly(*one))
                    continue;
                // "How do I use this", and not "how do I use chopsticks". "Musik aus", and not "Musik aus den 80ern".
                const QStringList orders = words->orders.value(one.key()), about = words->about.value(one.key());
                const int others = beyond({&words->asks, &words->how, &words->media}, {&orders, &about, &words->changes});
                const bool only = !others;
                // "I forgot my wifi password": one word that is on no list is still no other subject. A question has one: "how to fix a phone screen".
                const bool nearlyOnly = !whole && order != Get && others <= 1 && !hear && !asksSomething;
                if (whole && !only && one.key() == "help"_L1)
                    continue;
                const int score = !whole && !nearly(words->changes) ? 45 : only ? (whole ? 106 : 96) : nearlyOnly ? 90 : 60; // "Baja la tele" is about its sound, though "la tele" is an app.
                const auto there = std::find_if(found.begin(), found.end(), [&](const Answer &other) { return other.is[u"id"_s] == id && other.is[u"does"_s] == does; });
                if (there == found.end())
                    add(score, does, id, {});
                else
                    there->score = qMax(there->score, score);
            }
        }

        // Beside a search, the app that it may be about: "will it rain tomorrow", "BBC radio", "the news channel".
        const auto offer = [&](const QString &app, const QStringList &list, int score) {
            const QString id = u"io.github.oncrumpet."_s + app;
            if (has(id) && mentions(list) && std::none_of(found.cbegin(), found.cend(), [&](const Answer &one) { return one.is[u"id"_s] == id || one.is[u"does"_s] == app; }))
                add(score, u"app"_s, id, {});
        };
        const bool eyes = see || hear || open;
        const bool asks = asksSomething;
        const bool match = mentions(words->match), theMatch = match && saysOnly({&words->match}); // "Put the game on" is about sport.
        const bool games = mentions(words->games) && !(theMatch && eyes);
        // "Put on a timer", but not "play How You Remind Me"
        const bool begins = std::any_of(words->timers.cbegin(), words->timers.cend(), [&](const QString &one) { return words->together || key.plain().startsWith(one) || (words->timers != m_english.timers && key.plain().endsWith(one)); });
        const bool digits = std::any_of(whole.cbegin(), whole.cend(), [](QChar c) { return c.isDigit(); });
        offer(u"weather"_s, words->timers, hear && !begins && !digits ? 69 : 95);
        const bool sounds = hear || mentions(words->sounds); // 雨の音, the sound of rain
        // "Put on the weather in London", and not "play rain in the forest"
        const bool forecast = !words->together && !mentions(words->channels) && std::any_of(words->weather.cbegin(), words->weather.cend(), [&](const QString &one) {
            return one.contains(u' ') && (key.plain() + u' ').startsWith(one + u' ') && !words->sky.contains(one.section(u' ', 0, 0));
        });
        offer(u"weather"_s, words->weather, forecast || (saysOnly({&words->weather, &words->fresh}) && !mentions(words->channels)) ? 95 : sounds ? 69 : 90);
        // "Rain tomorrow", and a song about rain. "What time is it", and "what time is the match".
        for (QStringList list : {words->clock, words->sky}) {
            const bool only = !sounds && !match && saysOnly({&list, &words->weather, &words->asks});
            if (!only && words->together) // 해 is the sun, and the end of 필요해.
                list.removeIf([](const QString &one) { return one.size() < 2; });
            offer(u"weather"_s, list, only ? 90 : 45);
        }
        // "Radio Nova", "Oui FM": so stations are called.
        const QStringList called = bare(sought).words();
        const bool likeOne = !words->together && !see && (called.size() == 2 || called.size() == 3) && (sender.contains(called.first()) || sender.contains(called.last()));
        const bool station = likeOne || ((mentions(words->stations) || digits) && saysOnly({&words->stations, &sender, &words->fresh})); // "Listen to Radio 4", "radio nostalgie"
        for (const QStringList &list : {words->stations, sender})
            offer(u"radio"_s, list, station ? (eyes ? 89 : 71) : eyes ? 87 : 69);
        const QStringList live = words->others.value(u"io.github.oncrumpet.live"_s);
        const bool guide = saysOnly({&words->live, &live}); // "The TV guide", "football live"
        if (guide)
            offer(u"live"_s, words->live, 97);
        if (news && !beside)
            offer(u"live"_s, words->kinds.value(kind), hear ? 87 : 45);
        offer(u"live"_s, words->live, how ? 45 : see || hear ? 87 : asks ? 75 : 60);
        offer(u"live"_s, words->kinds.value(u"news"_s), 45);
        offer(u"live"_s, words->channels, how ? 45 : see || hear ? 87 : open ? 84 : asks ? 75 : 69);
        if (match && !how)
            offer(u"live"_s, words->match, theMatch ? (eyes ? 87 : 69) : 45);
        if (games && !how && mentions(words->fresh) && !mentions(words->installs))
            offer(u"live"_s, words->games, 75);
        const QStringList photos = words->others.value(u"io.github.oncrumpet.photos"_s);
        // "Play a recording from my phone": the TV cannot reach in there itself. Not with anything else beside it, as "delete" or the name of a video.
        const bool fromPhone = mentions(words->fromPhone) && !how && !off && !mentions(words->asks) && !mentions(words->removes)
            && saysOnly({&words->fromPhone, &words->recorded, &words->videos, &photos, &words->listens, &words->mine, &words->channels});
        if (const QString id = u"io.github.oncrumpet.photos"_s; has(id) && mentions(photos) && ((mentions(words->mine) && saysOnly({&photos, &words->mine})) || (fromPhone && !mentions(words->videos)))) { // "Our holiday photos"
            const bool sure = std::any_of(found.cbegin(), found.cend(), [&](const Answer &one) { return one.is[u"id"_s] == id && one.is[u"sure"_s].toBool(); });
            found.removeIf([&](const Answer &one) { return one.is[u"id"_s] == id; });
            add(sure ? 100 : 97, u"app"_s, id, {}, sure);
        }
        offer(u"photos"_s, photos, 45);
        // "Connect my iPhone to the TV", "show my phone on the TV"
        if (mentions(words->phones) && (nearly(words->shares) || ((see || hear) && mentions(words->channels)))) {
            const bool only = saysOnly({&words->phones, &words->programs, &words->channels, &words->videos, &photos, &words->asks, &words->how}, {&words->shares});
            if (only)
                found.removeIf([](const Answer &one) { return one.is[u"id"_s].toString().endsWith(u".cast"_s); });
            offer(u"cast"_s, words->phones, only ? 106 : 45);
        } else if (fromPhone && (see || hear || mentions(photos) || mentions(words->videos) || mentions(words->recorded)))
            offer(u"cast"_s, words->fromPhone, mentions(photos) && !mentions(words->videos) ? 96 : 106);
        const QString edges = u' ' + lineOf(whole).plain() + u' ';
        const bool isRemoved = std::any_of(words->removes.cbegin(), words->removes.cend(), [&](const QString &one) { return words->together ? edges.contains(one + u' ') : edges.startsWith(u' ' + one + u' ') || edges.endsWith(u' ' + one + u' '); });
        QStringList parts; // of the TV: "remove the sound" is about no app
        for (const QStringList &one : words->about)
            parts += one;
        const bool isPart = saysOnly({&words->removes, &live, &sender, &words->channels}, {&parts});
        offer(u"market"_s, words->removes, isRemoved && !off && !isPart && !hear && !mentions(words->mine) ? 89 : 60); // "Delete Netflix", and not "delete my history" or "apaga a luz"
        if (mentions(words->mine) && saysOnly({&words->videos, &words->mine}))
            offer(u"photos"_s, words->videos, 69); // "The video of my wedding"
        const QString plain = lineOf(whole).plain();
        // Who says "ich will Tetris spielen" plays, and in "kannst du Helene Fischer spielen" the TV shall.
        const bool iPlay = !words->together && std::any_of(words->I.cbegin(), words->I.cend(), [&](const QString &one) { return plain.startsWith(one + u' '); });
        const bool playsAtEnd = (iPlay || mentions(words->gameNames)) && std::any_of(words->toPlay.cbegin(), words->toPlay.cend(), [&](const QString &one) { return plain.endsWith(u' ' + one); });
        const bool plays = !see && (playsAtEnd || (order && std::any_of(words->plays.cbegin(), words->plays.cend(), [&](const QString &one) { return words->together ? plain.startsWith(one) || plain.endsWith(one) : (u' ' + plain + u' ').contains(u' ' + one + u' '); })));
        const bool opens = order == Open; // "open Netflix" is no search for videos.
        const bool asksWeb = asks && !see && !hear; // "Who Wants to Be a Millionaire" is something to watch.
        if (has(browser)) {
            const bool onWeb = !see && !hear && mentions(words->onWeb); // "Search the internet for flights"
            add(asksWeb || onWeb ? 50 : see || hear || news ? 88 : 70, u"video"_s, {}, look);
            add(asks || onWeb ? 70 : opens ? 80 : 50, u"web"_s, {}, look);
        }
        const bool installs = mentions(words->installs);
        // "I want to play", "are there any games?", "download games": any game at all.
        const bool play = mentions(words->plays) || mentions(words->toPlay);
        const bool isNamed = std::any_of(words->games.cbegin(), words->games.cend(), [&](const QString &one) { return !sought.find(one).isEmpty(); }); // and not only "spiel", the order
        const bool today = !installs && !play && mentions(words->fresh); // "Is there a game on tonight" is about sport.
        const bool nothing = !words->together || sought.plain() == plain || words->anyGame.contains(sought.plain()) || words->plays.contains(sought.plain()); // ヨガがしたい is no game.
        const bool anyGame = !see && !today && ((games && isNamed && !match) || (play && nothing && !match)) && saysOnly({&words->games, &words->plays, &words->toPlay, &words->anyGame, &words->mine, &words->asks, &words->how, &words->installs, &words->gets, &words->programs});
        // "Delete an app", "how do I install apps on this TV": Crumpet Market itself.
        // Shahid is an app and the Arabic for "watch".
        const bool isVerb = order && std::any_of(words->start.cbegin(), words->start.cend(), [&](const Phrase &phrase) { return phrase.words == sought.plain(); });
        const bool anyApp = !games && !see && !hear && !isVerb && ((how && installs) || mentions(words->appWords) || (installs && saysOnly({&words->installs, &words->gets}))) && saysOnly({&words->appWords, &words->programs, &words->anyApp, &words->asks, &words->how, &words->installs, &words->gets, &words->anyGame});
        if (has(market) && anyGame) {
            add(107, u"market"_s, {}, words->game); // before the page about the internet: "games without internet"
        } else if (has(market) && anyApp) {
            found.removeIf([&](const Answer &one) { return one.is[u"id"_s] == market && one.score < 94; }); // "Delete an app" was found by "delete" already.
            if (std::none_of(found.cbegin(), found.cend(), [&](const Answer &one) { return one.is[u"id"_s] == market; }))
                add(94, u"app"_s, market, {});
        } else if (has(market) && ((!asksWeb && kind.isEmpty() && !core.isEmpty()) || (order == Get && !how))) {
            // Market compares names, so every word too many is in the way. But "Game of Thrones" stays whole.
            // Without spaces a letter that is an article can as well be the beginning of the name.
            Line game = order == Get || order == Open ? without(bare(sought), words->programs) : sought;
            if (!words->together)
                game = trimmed(bare(game));
            const qsizetype count = game.words().size();
            bool only = false; // "a game", and nothing about which
            if (games && !(see && order != Want)) {
                Line which = key;
                QStringList names = words->games;
                for (const QString &one : words->games)
                    for (const QString &join : words->joinsOrTitle)
                        names.prepend(one + join);
                only = names.contains(which.plain());
                for (const QString &one : names)
                    if (which.take(one, true) || which.take(one, false)) {
                        game = trimmed(which);
                        break;
                    }
                const QStringList left = game.words();
                if (std::all_of(left.cbegin(), left.cend(), [&](const QString &word) { return words->anyGame.contains(word) || words->little.contains(word) || words->fresh.contains(word); }))
                    game = lineOf(words->game); // "Free games for kids": Market would look for apps called "kids".
            }
            // "Get the Netflix app", "chess app"
            const bool app = mentions(words->appWords);
            if (app)
                game = trimmed(bare(without(game, words->programs)));
            for (const QString &one : words->gets)
                if (game.take(one, false))
                    game = bare(game);
            const bool page = std::any_of(found.cbegin(), found.cend(), [](const Answer &one) { return one.is[u"does"_s] == u"place"_s; }); // "Baixar o volume"
            const bool wants = only || order == Want || order == Get;
            if (games || plays || app || count <= 3 || order == Get)
                add(order == Get ? (page ? 80 : 98) : (games && wants) || plays ? 92 : opens || app ? 82 : games ? (hear ? 87 : 69) : 30, u"market"_s, {}, only ? words->game : game.said());
        } else if (has(market) && (asksWeb || how) && (installs || games) && !match && !today) { // "How do I install Netflix", "do you have puzzle games?"
            Line name = lineOf(whole);
            for (const QStringList *list : {&words->installs, &words->how, &words->asks, &words->appWords, games ? &words->games : &words->programs})
                for (const QString &one : *list) // the longest first: "how do I" before "how"
                    for (Line next = name; next.takeOut(one) && !next.isEmpty(); )
                        name = next;
            // Inside a name such a word stays: "Need for Speed", 开心消消乐.
            const auto edge = [&](const QStringList &list) { return std::any_of(list.cbegin(), list.cend(), [&](const QString &one) { return (!words->together || one.size() > 1) && name.take(one, true); }); };
            while (edge(words->fillers) || edge(words->little) || edge(words->channels)) { }
            name = trimmed(name);
            add(60, u"market"_s, {}, name.said());
        }
    }

    std::stable_sort(found.begin(), found.end(), [](const Answer &a, const Answer &b) { return a.score > b.score; });
    QVariantList list;
    for (const Answer &one : found.first(qMin(found.size(), 5))) {
        QVariantMap is = one.is;
        if (!list.isEmpty() || off)
            is[u"sure"_s] = false;
        list << is;
    }
    // "Watch Dogs" and "I Want It That Way" are titles: the sentence as it is, where only a bare order was taken off.
    // After "give me" or "I want" somebody who is spoken to makes it a title: "I Want You Back".
    const bool searches = std::any_of(words->searches.cbegin(), words->searches.cend(), [&](const QString &one) { return !lineOf(typed).find(one).isEmpty(); }); // "Find Love Actually"
    const bool stays = order == Want && !searches && std::any_of(words->stays.cbegin(), words->stays.cend(), [&](const QString &one) { Line line = sought; return line.plain() == one || line.take(one, false); });
    const bool exact = order && !youTube && site.isEmpty() && has(browser) && typed != look && lineOf(typed).words().size() <= 8 && typed.size() <= 45 && !list.isEmpty()
        && !list.first().toMap()[u"sure"_s].toBool() && (stays || (!said.has(Polite) && !words->articles.contains(sought.words().value(0))));
    if (exact && stays && QStringList{u"video"_s, u"web"_s, u"market"_s}.contains(list.first().toMap()[u"does"_s].toString()))
        list = QVariantList{QVariantMap{{u"does"_s, u"video"_s}, {u"id"_s, QString()}, {u"words"_s, typed}, {u"sure"_s, false}, {u"exact"_s, true}}} << list.first(qMin(list.size(), 4));
    else if (exact)
        list = list.first(qMin(list.size(), 4)) << QVariantMap{{u"does"_s, u"video"_s}, {u"id"_s, QString()}, {u"words"_s, typed}, {u"sure"_s, false}, {u"exact"_s, true}};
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
