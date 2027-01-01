// What the screens see of podcasts: the shows to choose from, and one show with its episodes. What plays, and what
// was kept, is Radio's.
#pragma once
#include "ask.h"
#include "shows.h"
#include <QObject>
#include <QSet>
#include <QVariantMap>
#include <functional>

class Kept;
class Marks;

class Podcasts : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY listChanged)
    Q_PROPERTY(bool looking READ looking NOTIFY listChanged)
    /// Nobody answered, and there is no list from an earlier time.
    Q_PROPERTY(bool silent READ silent NOTIFY listChanged)
    /// A letter out of kinds, or "" for all.
    Q_PROPERTY(QString kind READ kind WRITE setKind NOTIFY listChanged)
    Q_PROPERTY(QStringList kinds READ kinds CONSTANT)
    /// Two letters, or "" for all.
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY listChanged)
    Q_PROPERTY(QStringList languages READ languages NOTIFY listChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY listChanged)

    /// { id, kind, name, by, about, cover, grown, inOrder }: the one that is open
    Q_PROPERTY(QVariantMap show READ show NOTIFY showChanged)
    Q_PROPERTY(int episodes READ episodes NOTIFY showChanged)
    Q_PROPERTY(bool opening READ opening NOTIFY showChanged)
    Q_PROPERTY(bool missing READ missing NOTIFY showChanged)
public:
    /// CACHE is where the list is kept. ADDRESS is where it comes from. LANGUAGE is that of the device.
    Podcasts(Kept *kept, Marks *marks, const QString &cache, const QString &address, const QString &language, const Way &way = {}, QObject *parent = nullptr);
    QString wayTo(const QString &address) const { return m_way ? m_way(address) : address; }

    int count() const { return int(m_found.size()); }
    bool looking() const { return m_looking; }
    bool silent() const { return m_silent; }
    QString kind() const { return m_kind; }
    void setKind(const QString &kind) { m_kind = kind; m_search.clear(); find(); }
    QStringList kinds() const;
    QString language() const { return m_language; }
    void setLanguage(const QString &language) { m_language = language; m_search.clear(); find(); }
    QStringList languages() const { return m_list.languages(); }
    QString search() const { return m_search; }
    void setSearch(const QString &search) { m_search = search.simplified(); find(); }
    QVariantMap show() const;
    int episodes() const { return int(m_feed.episodes.size()); }
    bool opening() const { return m_opening; }
    bool missing() const { return m_missing; }

    /// The list is asked for here for the first time. FRESH: again, whatever is there.
    Q_INVOKABLE void look(bool fresh = false);
    Q_INVOKABLE QVariantMap at(int index) const;
    Q_INVOKABLE int indexOf(const QString &feed) const;
    Q_INVOKABLE void open(const QString &feed);
    /// { id, name, about, day, length, grown, at, done }
    Q_INVOKABLE QVariantMap episode(int index) const;
    Q_INVOKABLE void setDone(int index, bool is);
    /// Keeps the show on the first page, or takes it off.
    Q_INVOKABLE void keep(const QString &feed, bool is);
    Q_INVOKABLE bool isOwn(const QString &feed) const;

    /// A child has the device, or nobody knows yet: then without what is not for children.
    void setGrown(bool is);
    bool grown() const { return m_grown; }
    /// What of the open show may be seen, in the order of the feed.
    const shows::Feed &feed() const { return m_feed; }
    /// What an episode is known by: its show and its own number.
    static QString idOf(const QString &feed, const shows::Episode &episode) { return feed + u'\n' + episode.id; }
    /// What a picture on the internet is called for image://cover.
    static QString coverOf(const QString &address);

    /// How long the list is good, in seconds. A new one is made each week.
    int patience = 7 * 24 * 3600;
Q_SIGNALS:
    void listChanged();
    void showChanged();
    /// The list was asked for again, and nobody answered.
    void notFetched();
private:
    using Answer = std::function<void(const QByteArray &answer)>;
    void get(const QString &address, qint64 most, const Answer &then);
    void fetch();
    void find();
    void take(const shows::List &list);
    shows::Show known(const QString &feed) const;
    void setFeed(const shows::Feed &feed);
    void notForChildren(const QString &feed);
    Kept *m_kept;
    Marks *m_marks;
    const QString m_file, m_address;
    const Way m_way;
    QNetworkAccessManager m_net;
    shows::List m_list;
    QList<int> m_found;
    QString m_kind, m_language, m_search;
    bool m_looking = false, m_silent = false, m_asked = false, m_fresh = false, m_fetching = false, m_grown = false;
    bool m_opening = false, m_missing = false;
    shows::Show m_open; // As the list has it
    shows::Feed m_whole, m_feed;
    int m_turn = 0;
    QSet<QString> m_marked; // Feeds that turned out not to be for children
};
