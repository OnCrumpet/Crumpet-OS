#include "podcasts.h"
#include "kept.h"
#include "marks.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QtConcurrentRun>

using namespace Qt::StringLiterals;
using shows::Episode;
using shows::Feed;
using shows::Show;

// A daily show with ten years of notes has some twenty megabytes.
static constexpr qint64 largestFeed = 48'000'000, largestList = 40'000'000;

Podcasts::Podcasts(Kept *kept, Marks *marks, const QString &cache, const QString &address, const QString &language, const Way &way, QObject *parent)
    : QObject(parent), m_kept(kept), m_marks(marks), m_file(cache + u"/podcasts-1.gz"_s), m_address(address), m_way(way), m_language(language.left(2).toLower())
{
    QDir().mkpath(cache);
}

QStringList Podcasts::kinds() const
{
    QStringList all;
    for (const QChar letter : shows::kinds())
        all << QString(letter);
    return all;
}

QString Podcasts::coverOf(const QString &address)
{
    return address.isEmpty() ? QString() : QStringList{u"web"_s, u"keep"_s, u"web"_s, QString(), address}.join(u'\n');
}

void Podcasts::get(const QString &address, qint64 most, const Answer &then)
{
    auto *reply = askWebsite(m_net, address, most, m_way);
    connect(reply, &QNetworkReply::finished, this, [reply, then] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            qWarning() << "Podcasts:" << reply->errorString();
        then(reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray());
    });
}

void Podcasts::look(bool fresh)
{
    if (m_asked && !fresh && !m_silent)
        return;
    m_asked = true;
    m_silent = false;
    m_fresh = fresh;
    if (m_list.size()) { // The one that is there stays meanwhile.
        fetch();
        return;
    }
    m_looking = true;
    Q_EMIT listChanged();
    // Reading it takes most of a second on a small device.
    QtConcurrent::run([file = m_file] {
        QFile from(file);
        return from.open(QIODevice::ReadOnly) ? shows::List::read(from.readAll()) : shows::List();
    }).then(this, [this, fresh](const shows::List &list) {
        const auto age = QFileInfo(m_file).lastModified().secsTo(QDateTime::currentDateTime());
        if (list.size())
            take(list);
        // An old one is shown at once as well.
        if (!list.size() || fresh || age < 0 || age >= patience)
            fetch();
    });
}

void Podcasts::fetch()
{
    if (std::exchange(m_fetching, true))
        return;
    get(m_address, largestList, [this](const QByteArray &answer) {
        QtConcurrent::run([answer, file = m_file] {
            shows::List list = shows::List::read(answer);
            // What is no list never takes the place of one.
            if (QSaveFile to(file); list.size() && to.open(QIODevice::WriteOnly) && to.write(answer) == answer.size())
                to.commit();
            return list;
        }).then(this, [this](const shows::List &list) {
            m_fetching = false;
            // One that is looked at is not changed under somebody's fingers. The new one is there the next time.
            if (list.size() && (!m_list.size() || m_fresh))
                take(list);
            m_looking = false;
            m_silent = !m_list.size();
            if (!list.size() && !m_silent && m_fresh)
                Q_EMIT notFetched();
            m_fresh = false;
            Q_EMIT listChanged();
        });
    });
}

void Podcasts::take(const shows::List &list)
{
    m_list = list;
    m_looking = false;
    // In a language that hardly anybody makes one in there is something all the same.
    if (!m_language.isEmpty() && !m_list.languages().contains(m_language))
        m_language.clear();
    find();
    // Some were kept, played or opened before the list was there, or before it had the mark.
    QStringList feeds{m_open.feed};
    for (const Show &one : m_kept->shows())
        feeds << one.feed;
    for (const Kept::Heard &one : m_kept->lately())
        feeds << one.feed;
    feeds.removeAll(QString());
    feeds.removeDuplicates();
    for (const QString &feed : m_list.grownOf(feeds))
        notForChildren(feed);
}

void Podcasts::find()
{
    m_found = m_search.isEmpty() ? m_list.of(m_kind, m_language, m_grown) : m_list.named(m_search, m_language, m_grown);
    Q_EMIT listChanged();
}

void Podcasts::setGrown(bool is)
{
    if (std::exchange(m_grown, is) == is)
        return;
    find();
    setFeed(m_whole);
}

static QVariantMap about(const Show &one)
{
    return {{u"kind"_s, u"show"_s}, {u"id"_s, one.feed}, {u"name"_s, one.name}, {u"by"_s, one.by}, {u"about"_s, one.about}, {u"cover"_s, Podcasts::coverOf(one.cover)},
        {u"kinds"_s, one.kinds.split(QString(), Qt::SkipEmptyParts)}, {u"language"_s, one.language}, {u"grown"_s, one.grown}};
}

QVariantMap Podcasts::at(int index) const
{
    return index >= 0 && index < m_found.size() ? about(m_list.at(m_found[index])) : QVariantMap();
}

int Podcasts::indexOf(const QString &feed) const
{
    for (int i = 0; i < count(); ++i)
        if (m_list.isOf(m_found[i], feed))
            return i;
    return -1;
}

void Podcasts::notForChildren(const QString &feed)
{
    m_marked << feed;
    m_kept->setGrown(feed);
    if (m_open.feed == feed && !std::exchange(m_open.grown, true))
        setFeed(m_whole);
}

Show Podcasts::known(const QString &feed) const
{
    const auto marked = [&](Show one) { one.grown = one.grown || m_marked.contains(feed) || !m_list.grownOf({feed}).isEmpty(); return one; };
    if (m_open.feed == feed)
        return marked(m_open);
    for (const Show &one : m_kept->shows())
        if (one.feed == feed)
            return marked(one);
    if (const int index = m_list.find(feed); index >= 0)
        return marked(m_list.at(index));
    return marked({.feed = shows::safe(feed)});
}

void Podcasts::open(const QString &feed)
{
    const int turn = ++m_turn;
    const Show is = known(feed);
    if (is.feed.isEmpty())
        return;
    // The one that was open last is still there.
    const bool same = m_whole.show.feed == is.feed && !m_whole.episodes.isEmpty();
    m_open = is;
    m_missing = false;
    m_opening = !same;
    if (!m_list.size())
        look();
    if (!same)
        m_whole = m_feed = {};
    Q_EMIT showChanged();
    get(is.feed, largestFeed, [this, turn, feed = is.feed](const QByteArray &answer) {
        if (turn != m_turn)
            return;
        QtConcurrent::run([answer, feed] { return shows::readFeed(answer, feed); }).then(this, [this, turn](const Feed &found) {
            if (turn != m_turn)
                return;
            m_opening = false;
            m_missing = found.episodes.isEmpty() && m_whole.episodes.isEmpty();
            // The same again changes nothing under somebody's fingers.
            if (found.episodes.isEmpty() || (!m_whole.episodes.isEmpty() && found.episodes.size() == m_whole.episodes.size() && found.episodes[0].id == m_whole.episodes[0].id)) {
                Q_EMIT showChanged();
                return;
            }
            setFeed(found);
        });
    });
}

void Podcasts::setFeed(const Feed &feed)
{
    m_whole = m_feed = feed;
    if ((feed.show.grown || m_open.grown) && !m_open.feed.isEmpty())
        notForChildren(m_open.feed);
    if (!m_grown) {
        if (feed.show.grown || m_open.grown)
            m_feed.episodes.clear();
        m_feed.episodes.removeIf([](const Episode &one) { return one.grown; });
    }
    Q_EMIT showChanged();
}

QVariantMap Podcasts::show() const
{
    Show one = m_open;
    const Show &said = m_feed.show;
    one.grown = one.grown || said.grown;
    // What it says itself is newer than the list.
    if (!said.name.isEmpty()) {
        one.name = said.name;
        one.by = said.by.isEmpty() ? one.by : said.by;
        one.cover = said.cover.isEmpty() ? one.cover : said.cover;
    }
    QVariantMap out = about(one);
    if (!m_feed.about.isEmpty())
        out[u"about"_s] = m_feed.about;
    out[u"inOrder"_s] = m_feed.inOrder;
    return out;
}

QVariantMap Podcasts::episode(int index) const
{
    if (index < 0 || index >= m_feed.episodes.size())
        return {};
    const Episode &one = m_feed.episodes[index];
    const QString id = idOf(m_open.feed, one);
    const Marks::Mark mark = m_marks->of(id);
    return {{u"id"_s, id}, {u"name"_s, one.name}, {u"about"_s, one.about}, {u"day"_s, one.day}, {u"length"_s, mark.length ? mark.length : one.length}, {u"grown"_s, one.grown},
        {u"at"_s, mark.at}, {u"done"_s, mark.done}, {u"heard"_s, mark.day}};
}

void Podcasts::setDone(int index, bool is)
{
    if (index < 0 || index >= m_feed.episodes.size())
        return;
    m_marks->setDone(idOf(m_open.feed, m_feed.episodes[index]), is);
    Q_EMIT showChanged();
}

void Podcasts::keep(const QString &feed, bool is)
{
    Show one = known(feed);
    if (m_open.feed == feed && !m_feed.show.name.isEmpty()) {
        one.name = m_feed.show.name;
        one.grown = one.grown || m_feed.show.grown;
        if (!m_feed.show.cover.isEmpty())
            one.cover = m_feed.show.cover;
    }
    if (!one.name.isEmpty())
        m_kept->setShow(one, is);
}

bool Podcasts::isOwn(const QString &feed) const
{
    return m_kept->isShow(feed);
}
