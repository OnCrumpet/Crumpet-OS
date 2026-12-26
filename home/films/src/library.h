// All films and series there are, from this device, from what is plugged in and from shared folders.
#pragma once
#include "../../photos/src/drives.h"
#include "scan.h"
#include "seen.h"
#include <QFileSystemWatcher>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QThreadPool>
#include <QTimer>
#include <QVariantList>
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
    Q_PROPERTY(bool both READ both NOTIFY changed)
    /// Those that are shown, by at().
    Q_PROPERTY(int count READ count NOTIFY changed)
    /// What was begun and not seen to its end, and the next episode of a series. As at() has it.
    Q_PROPERTY(QVariantList going MEMBER m_going NOTIFY changed)
    /// "all", "films", "series" or "new" for what was not seen yet
    Q_PROPERTY(QString kind READ kind WRITE setKind NOTIFY changed)
    /// "name", "added" or "year"
    Q_PROPERTY(QString order READ order WRITE setOrder NOTIFY changed)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY changed)
    /// Covers that were missing may be there now.
    Q_PROPERTY(int fresh MEMBER m_fresh NOTIFY freshChanged)
public:
    /// COVERS has to live longer. DATA is where this app keeps things, CACHE where it may lose them.
    Library(Covers *covers, const QString &data, const QString &cache, QObject *parent = nullptr);
    ~Library() override;
    /// Before the app ends. False if something is stuck in a drive that does not answer.
    bool leave();

    QVariantList places() const;
    bool looking() const;
    bool any() const { return !m_all.isEmpty(); }
    bool both() const;
    int count() const { return int(m_shown.size()); }
    QString kind() const { return m_kind; }
    void setKind(const QString &kind);
    QString order() const { return m_order; }
    void setOrder(const QString &order);
    QString search() const { return m_search; }
    void setSearch(const QString &search);

    /// { id, name, year, series, picture, film, share, whole, about }: picture is for image://cover, and
    /// film says that it is one out of the film.
    Q_INVOKABLE QVariantMap at(int index) const;
    Q_INVOKABLE int indexOf(const QString &id) const;
    /// The same with { plot, place, next, pieces: [{ name, head, number, share, whole, left, picture, film }] }
    /// next is the piece to go on with. Nothing if it is not there any more.
    Q_INVOKABLE QVariantMap title(const QString &id) const;
    Q_INVOKABLE void setPlace(const QString &id, bool on);
    Q_INVOKABLE void again();
    Q_INVOKABLE void setSeen(const QString &id, int piece, bool seen);
    /// Plays it where it was left, or from its BEGINNING.
    Q_INVOKABLE void play(const QString &id, int piece, bool beginning);
    /// Not any more, if it still waits for a shared folder to answer.
    Q_INVOKABLE void giveUp();
    /// The sticks that are plugged in now.
    void setDrives(const QList<Drive> &drives);
public Q_SLOTS:
    /// What the player says.
    void reached(qint64 place, qint64 duration);
    void ended(const QString &how);
Q_SIGNALS:
    void placesChanged();
    void changed();
    void freshChanged();
    /// It is asked for, which can take a while with a shared folder.
    void opening(const QString &title);
    /// The player is to start with this. around: whether "next" and "previous" lead anywhere, in Film's words.
    void start(const QString &path, const QString &title, qint64 from, const QString &around);
    /// It came back: with the piece that is next now.
    void back(const QString &id, int piece);
    /// Something to tell the person.
    void told(const QString &text);
private:
    struct Place {
        QString id, name, sign;
        QStringList tops = {};
        Share *share = nullptr;
        QList<shelf::File> files = {}; // Of a share: what was kept of it, with its notes
        QList<shelf::Title> titles = {};
        QString trouble = {};
        bool looking = false, password = false;
        std::shared_ptr<std::atomic_bool> stop = std::make_shared<std::atomic_bool>(false);
    };
    struct Known { const shelf::Title *title; const Place *place; };
    struct Plays { QString id; int piece = 0, part = 0; QString key; QStringList files; qint64 place = 0; bool running = false, started = false; int turn = 0; } m_plays;
    void add(Place place);
    void look(const QString &id);
    void scanIt(const QString &id, const QString &base);
    void found(const QString &id, const std::shared_ptr<std::atomic_bool> &stop, const QList<shelf::File> &files, const QList<shelf::Title> &titles, const QStringList &folders, bool young, bool last);
    /// Files changed the list of shared folders, or their passwords.
    void renewNetwork();
    void sharesChanged();
    void gather();
    void playPart(qint64 from);
    QString keptIn(const QString &place) const;
    bool isOn(const QString &id) const;
    Place *place(const QString &id);
    Known find(const QString &id) const;
    int nextOf(const shelf::Title &title) const;
    void sayWhy(const Known &known);
    QVariantMap about(const Known &known) const;
    QVariantMap picture(const Known &known, const QString &beside, const QString &besideStamp, const shelf::Piece &piece) const;

    std::unique_ptr<Network> m_network;
    Covers *m_covers;
    const QString m_cache;
    SeenFilms m_seen;
    QSettings m_settings;
    QFileSystemWatcher m_watcher;
    QFileSystemWatcher m_settingsOfFiles;
    QTimer m_changed, m_growing, m_renew;
    std::vector<std::unique_ptr<Place>> m_places; // Kept where they are: m_all points into them.
    QList<Known> m_all, m_shown;
    QVariantList m_going;
    QString m_kind, m_order, m_search, m_filesStamp;
    int m_fresh = 0;
    bool m_left = false;
    /// Ends showing the shared folders to every program, and tries until nothing in there is in use.
    void letGo();
    Share *newShare(const QString &address);
    QList<QPointer<Share>> m_shares; // Also those that were taken off, until they have their answer
    QString m_mounted; // Where shared folders are shown, since one was opened here. "" for nowhere
    QTimer m_letGo;
    int m_tries = 0;
    QSet<QString> m_offNow; // Sticks: only until they are taken out, as the next one gets the same name.
    QThreadPool m_pool;
    Drives m_drives; // The first one to go: it waits for a stick that is being opened, and things still happen then.
};
