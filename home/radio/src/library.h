// The music there is, from this device, from what is plugged in and from shared folders. Much of it is as in
// Crumpet Films (../../films/src/library.h).
#pragma once
#include "../../photos/src/drives.h"
#include "songs.h"
#include <QFileSystemWatcher>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QSettings>
#include <QThreadPool>
#include <QTimer>
#include <QVariantList>
#include <atomic>
#include <functional>
#include <memory>

class Covers;
class Network;
class Share;

class Library : public QObject
{
    Q_OBJECT
    /// { id, name, sign, on, looking, trouble, password, count }
    Q_PROPERTY(QVariantList places READ places NOTIFY placesChanged)
    Q_PROPERTY(bool looking READ looking NOTIFY placesChanged)
    /// There is something, whatever is searched for.
    Q_PROPERTY(bool any READ any NOTIFY changed)
    /// Albums that are shown, by at().
    Q_PROPERTY(int count READ count NOTIFY changed)
    /// "name", "by" or "added"
    Q_PROPERTY(QString order READ order WRITE setOrder NOTIFY changed)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY changed)
    /// Covers that were missing may be there now.
    Q_PROPERTY(int fresh MEMBER m_fresh NOTIFY freshChanged)
public:
    /// What to put before the program that looks into songs, for a folder.
    using Wall = std::function<QStringList(const QString &folder)>;
    Library(Covers *covers, const QString &data, const QString &cache, const QString &helper, Wall wall, QObject *parent = nullptr);
    ~Library() override;
    /// Nothing is looked at before somebody opens the music.
    Q_INVOKABLE void open();
    /// Before the app ends. False if something is stuck in a drive that does not answer.
    bool leave();

    QVariantList places() const;
    bool looking() const;
    bool any() const { return !m_all.isEmpty(); }
    int count() const { return int(m_shown.size()); }
    QString order() const { return m_order; }
    void setOrder(const QString &order);
    QString search() const { return m_search; }
    void setSearch(const QString &search);

    /// { id, name, by, year, cover }: cover is for image://cover
    Q_INVOKABLE QVariantMap at(int index) const;
    Q_INVOKABLE int indexOf(const QString &id) const;
    /// The same with { place, length, songs: [{ title, by, length, number, id }] }, or nothing if it is not there any more.
    Q_INVOKABLE QVariantMap album(const QString &id) const;
    Q_INVOKABLE void setPlace(const QString &id, bool on);
    Q_INVOKABLE void again();
    /// The sticks that are plugged in now.
    void setDrives(const QList<Drive> &drives);

    struct Piece { QString album, name, title, by, cover, path, place; int length = 0; };
    /// The songs of an album, in order. Without an id those of all that are shown.
    QList<Piece> pieces(const QString &album) const;
    /// By what a playlist knows a song: its address in a shared folder, or its path on this device or a stick.
    static QString keyOf(const Piece &piece) { return keyOf(QString(piece.place + u'\n' + piece.path)); }
    /// ID: as in album()
    static QString keyOf(const QString &id);
    /// Those of these songs that are there now.
    QHash<QString, Piece> find(const QSet<QString> &keys) const;
    /// Calls DONE with where each of these places is now, for the wall, once shared folders have answered.
    void reach(const QStringList &places, std::function<void(const QHash<QString, QString> &bases, const QStringList &folders, const QString &trouble)> done);
    /// Music plays from a shared folder, so it is not closed.
    void setInUse(bool is) { m_inUse = is; }
Q_SIGNALS:
    void placesChanged();
    void changed();
    void freshChanged();
    void told(const QString &text);
    /// This stick is gone.
    void gone(const QString &place);
private:
    struct Place {
        QString id, name, sign;
        QStringList tops = {};
        Share *share = nullptr;
        QList<songs::Song> songs = {};
        QList<songs::Album> albums = {};
        QString trouble = {}, base = {};
        bool looking = false, password = false;
        std::shared_ptr<std::atomic_bool> stop = std::make_shared<std::atomic_bool>(false);
    };
    struct Known { const songs::Album *album; const Place *place; };
    struct Found { QList<songs::Song> songs; QList<songs::Picture> pictures; QStringList folders; bool whole = true, young = false; };
    static Found scan(const QString &root, const QStringList &tops, const std::atomic_bool &stop);
    /// Asks the helper about those that are not known.
    void askAbout(const QString &base, const QStringList &tops, QList<songs::Song> &all, const std::atomic_bool &stop, const std::function<void()> &sofar) const;
    void add(Place place);
    void look(const QString &id);
    void scanIt(const QString &id, const QString &base);
    void renewNetwork();
    void sharesChanged();
    void gather();
    void letGo();
    Share *newShare(const QString &address);
    QString keptIn(const QString &place) const;
    bool isOn(const QString &id) const;
    Place *place(const QString &id) const;
    Known find(const QString &id) const;
    static Piece pieceOf(const Known &known, const songs::Song &song, const QString &cover);
    QString coverOf(const Known &known) const;
    QVariantMap about(const Known &known) const;

    std::unique_ptr<Network> m_network;
    Covers *m_covers;
    const QString m_cache, m_helper;
    const Wall m_wall;
    QSettings m_settings;
    QFileSystemWatcher m_watcher, m_settingsOfFiles;
    QTimer m_changed, m_growing, m_renew, m_letGo;
    std::vector<std::unique_ptr<Place>> m_places; // Kept where they are: m_all points into them.
    QList<Known> m_all, m_shown;
    QString m_order, m_search, m_filesStamp, m_mounted;
    QList<QPointer<Share>> m_shares;
    QSet<QString> m_offNow;
    int m_fresh = 0, m_tries = 0;
    bool m_left = false, m_opened = false, m_inUse = false;
    QThreadPool m_pool;
    std::unique_ptr<Drives> m_drives; // The first one to go: it waits for a stick that is being opened.
};
