// The pictures of films: image://cover/NAME, where NAME is what coverOf() gives. Either a picture that
// lies beside the film, or one out of the film itself.
#pragma once
#include <QCache>
#include <QHash>
#include <QMutex>
#include <QQuickAsyncImageProvider>
#include <QSet>
#include <QThreadPool>
#include <atomic>

/// KEEP: also after the app was closed, in the cache of this device. Not for sticks: what is on one
/// can be a visitor's. STAMP changes with the file.
QString coverOf(const QString &place, const QString &path, bool film, bool keep, const QString &stamp);

class Covers : public QQuickAsyncImageProvider
{
public:
    /// FOLDER is where they are kept.
    explicit Covers(const QString &folder);
    ~Covers() override;
    /// Where the files of a place are now. Without one, only what was kept is shown.
    void setBase(const QString &place, const QString &base);
    /// Takes away what was kept of all places but these, and makes nothing more of the others.
    void keepOnly(const QStringList &places);
    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &wanted) override;
    /// Nothing new is begun, and what runs is ended.
    void stop();
    /// Ended within this time, in milliseconds.
    bool wait(int time);
    QImage open(const QString &id, const QSize &wanted, const std::atomic_bool &unwanted);

private:
    friend class CoverAnswer;
    QImage make(const QString &path, bool film, const std::atomic_bool &unwanted);
    void clean() const;
    const QString m_folder;
    QMutex m_lock;
    QHash<QString, QString> m_bases;
    QCache<QString, QImage> m_known;
    QSet<QString> m_failed, m_kept;
    // Two, so that covers which are there already never wait for pictures out of films.
    QThreadPool m_quick, m_slow;
    std::atomic_bool m_stop = false;
    int m_asked = 0;
};
