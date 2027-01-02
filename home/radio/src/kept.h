// What a person kept: their stations and podcasts, and what they listened to lately.
#pragma once
#include "shows.h"
#include "stations.h"
#include <QObject>
#include <QVariantMap>

class Kept : public QObject
{
    Q_OBJECT
public:
    explicit Kept(const QString &file, QObject *parent = nullptr);
    struct Heard {
        QString kind = {};  // "station", "album", "playlist" or "episode"
        stations::Station station = {};
        QString album = {}, name = {}, by = {}, cover = {}; // Of an album, as the library calls it. A playlist has its name in both. Of an episode, see Podcasts::idOf()
        QString feed = {}, address = {}; // Of an episode
        int length = 0;
        bool grown = false;
        QString id() const { return kind == QLatin1String("station") ? station.id : album; }
    };
    const QList<stations::Station> &own() const { return m_own; }
    const QList<Heard> &lately() const { return m_lately; }
    bool isOwn(const QString &id) const;
    void setOwn(const stations::Station &station, bool is);
    const QList<shows::Show> &shows() const { return m_shows; }
    bool isShow(const QString &feed) const;
    void setShow(const shows::Show &show, bool is);
    /// It turned out that this show is not for children. Marks it, and its episodes that were played.
    void setGrown(const QString &feed);
    void heard(const Heard &what);
    void forgetLately();
    /// A playlist has another name now, or is gone when TO is empty.
    void renamed(const QString &playlist, const QString &to);
    /// A station has moved to another address.
    void moved(const stations::Station &station);
    static constexpr int most = 12;
Q_SIGNALS:
    void changed();
    /// The disk is full, for example.
    void couldNot();
private:
    void save();
    const QString m_file, m_showsFile;
    QList<stations::Station> m_own;
    QList<shows::Show> m_shows;
    QList<Heard> m_lately;
};
