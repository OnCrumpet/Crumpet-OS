// The covers of albums: image://cover/NAME, where NAME is what coverName() gives. Either a picture beside the
// songs, the one inside of a song, or that of a podcast, from where its makers have it. Much of it is as in Crumpet Films (../../films/src/covers.h).
#pragma once
#include "ask.h"
#include <QCache>
#include <QHash>
#include <QMutex>
#include <QQuickAsyncImageProvider>
#include <QSet>
#include <QThreadPool>
#include <atomic>
#include <functional>

/// KEEP: also after the app was closed. Not for sticks: what is on one can be a visitor's. STAMP changes with the file.
QString coverName(const QString &place, const QString &path, bool inside, bool keep, const QString &stamp);

class Covers : public QQuickAsyncImageProvider
{
public:
    /// WALL: what to put before HELPER, which takes a picture out of a song, for a folder.
    Covers(const QString &folder, const QString &helper, std::function<QStringList(const QString &folder)> wall);
    ~Covers() override;
    /// Where the files of a place are now. Without one, only what was kept is shown.
    void setBase(const QString &place, const QString &base);
    /// Takes away what was kept of all places but these.
    void keepOnly(const QStringList &places);
    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &wanted) override;
    void setWay(const Way &way) { m_way = way; }
    void stop() { m_stop = true; }
    /// Ended within this time, in milliseconds.
    bool wait(int time) { return m_pool.waitForDone(time); }
    QImage open(const QString &id, const QSize &wanted, const std::atomic_bool &unwanted);
private:
    QImage make(const QString &path, bool inside, const std::atomic_bool &unwanted);
    /// From a website: the picture of a podcast.
    QImage fetch(const QString &address, const std::atomic_bool &unwanted);
    void clean() const;
    const QString m_folder, m_helper;
    const std::function<QStringList(const QString &)> m_wall;
    Way m_way;
    QMutex m_lock;
    QHash<QString, QString> m_bases;
    QCache<QString, QImage> m_known;
    QSet<QString> m_failed, m_kept{QStringLiteral("web")}; // Those of podcasts stay, also before anybody looked for music.
    QThreadPool m_pool;
    std::atomic_bool m_stop = false;
    int m_asked = 0;
};
