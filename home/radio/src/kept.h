// What a person kept: their stations, and what they listened to lately.
#pragma once
#include "stations.h"
#include <QObject>
#include <QVariantMap>

class Kept : public QObject
{
    Q_OBJECT
public:
    explicit Kept(const QString &file, QObject *parent = nullptr);
    struct Heard {
        QString kind = {};  // "station" or "album"
        stations::Station station = {};
        QString album = {}, name = {}, by = {}, cover = {}; // Of an album, as the library calls it
        QString id() const { return kind == QLatin1String("station") ? station.id : album; }
    };
    const QList<stations::Station> &own() const { return m_own; }
    const QList<Heard> &lately() const { return m_lately; }
    bool isOwn(const QString &id) const;
    void setOwn(const stations::Station &station, bool is);
    void heard(const Heard &what);
    void forgetLately();
    /// A station has moved to another address.
    void moved(const stations::Station &station);
    static constexpr int most = 12;
Q_SIGNALS:
    void changed();
    /// The disk is full, for example.
    void couldNot();
private:
    void save();
    const QString m_file;
    QList<stations::Station> m_own;
    QList<Heard> m_lately;
};
