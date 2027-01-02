// What the screens see: the stations to choose from, what was kept, and what plays. It decides, and the
// screens in ../ui only show.
#pragma once
#include "deck.h"
#include "finder.h"
#include "kept.h"
#include "library.h"
#include "marks.h"
#include "playlists.h"
#include "podcasts.h"
#include <QPointer>
#include <QSettings>

class Radio : public QObject
{
    Q_OBJECT
    /// Two letters, or "" for the whole world.
    Q_PROPERTY(QString country READ country WRITE setCountry NOTIFY listChanged)
    /// "jazz" and the like, or "" for all.
    Q_PROPERTY(QString kind READ kind WRITE setKind NOTIFY listChanged)
    Q_PROPERTY(QStringList kinds READ kinds CONSTANT)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY listChanged)
    /// { id, name, about, kinds }
    Q_PROPERTY(QVariantList list READ list NOTIFY listChanged)
    Q_PROPERTY(bool looking READ looking NOTIFY listChanged)
    /// Nobody answered, so what is shown is old or nothing.
    Q_PROPERTY(bool silent READ silent NOTIFY listChanged)

    Q_PROPERTY(QVariantList own READ own NOTIFY keptChanged)
    /// The podcasts that were kept, each as in Podcasts::at()
    Q_PROPERTY(QVariantList shows READ shows NOTIFY keptChanged)
    /// { kind, id, name, about, kinds, cover }
    Q_PROPERTY(QVariantList lately READ lately NOTIFY keptChanged)
    /// Whether Radio Browser is told what was chosen.
    Q_PROPERTY(bool counts READ counts WRITE setCounts NOTIFY keptChanged)

    /// How fast podcasts are played
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY nowChanged)
    /// { state, station, episode, feed, id, name, title, by, album, cover, own, next, previous }. Without a state nothing is chosen.
    Q_PROPERTY(QVariantMap now READ now NOTIFY nowChanged)
    Q_PROPERTY(int at READ at NOTIFY moved)
    Q_PROPERTY(int length READ length NOTIFY moved)
    /// The window is not there. When nothing plays either, the app ends by itself after a while.
    Q_PROPERTY(bool hidden MEMBER m_hidden WRITE setHidden)
public:
    /// DATA is where what is kept is written, KNOWN the file with the stations that people know. HOME is the
    /// country of the device.
    Radio(Library *library, Finder *finder, Deck::Wall wall, const QString &data, const QString &known, const QString &home, QObject *parent = nullptr);
    Deck *deck() { return &m_deck; }
    Kept *kept() { return &m_kept; }
    Marks *marks() { return &m_marks; }
    /// Where episodes come from, and whether a child is there.
    void setPodcasts(Podcasts *podcasts);
    void setPlaylists(Playlists *playlists);

    QString country() const { return m_country; }
    void setCountry(const QString &country);
    QString kind() const { return m_kind; }
    void setKind(const QString &kind);
    QStringList kinds() const { return stations::kinds(); }
    QString search() const { return m_search; }
    void setSearch(const QString &search);
    QVariantList list() const;
    bool looking() const { return m_looking; }
    bool silent() const { return m_silent; }
    QVariantList own() const;
    QVariantList lately() const;
    QVariantList shows() const;
    double speed() const { return m_deck.speed(); }
    void setSpeed(double speed) { m_settings.setValue("speed", speed); m_deck.setSpeed(speed); }
    bool counts() const { return m_settings.value("counts", false).toBool(); }
    void setCounts(bool is) { m_settings.setValue("counts", is); Q_EMIT keptChanged(); }
    QVariantMap now() const;
    int at() const { return m_deck.place(); }
    int length() const { return m_deck.length(); }
    void setHidden(bool is) { m_hidden = is; rest(); }

    /// Radio Browser is asked for the first time here. FRESH: again, whatever was kept.
    Q_INVOKABLE void look(bool fresh = false);
    /// FROM says which list next and previous go through: "list", "own" or "lately".
    Q_INVOKABLE void playStation(const QString &id, const QString &from);
    /// From this song on, or in any order. Without an id everything that the library shows.
    Q_INVOKABLE void playAlbum(const QString &id, int from = 0, bool mixed = false);
    /// The same for a playlist.
    Q_INVOKABLE void playPlaylist(const QString &name, int from = 0, bool mixed = false);
    /// Of the show that is open in Podcasts, from where it was left or from its BEGINNING.
    Q_INVOKABLE void playEpisode(int index, bool beginning = false);
    /// One that was played lately.
    Q_INVOKABLE void playAgain(const QString &id);
    Q_INVOKABLE bool isOwn(const QString &id) const { return m_kept.isOwn(id); }
    /// Keeps a station, or takes it off.
    Q_INVOKABLE void keep(const QString &id, bool is);
    Q_INVOKABLE void forgetLately() { m_marks.forget(); m_kept.forgetLately(); }
    Q_INVOKABLE void toggle() { m_deck.toggle(); }
    Q_INVOKABLE void next() { m_deck.step(1); }
    Q_INVOKABLE void previous() { m_deck.previous(); }
    Q_INVOKABLE void seekBy(int seconds) { m_deck.seek(m_deck.place() + seconds); }

    /// How long the app stays when nobody sees or hears it, in milliseconds.
    int patience = 10 * 60 * 1000;
Q_SIGNALS:
    void listChanged();
    void keptChanged();
    void nowChanged();
    void moved();
    void told(const QString &text);
    /// Somebody wants to see it.
    /// Somebody asks for the app from outside. KIND as in kinds(), or empty for the app as it is.
    void wanted(const QString &kind = {});
    void done();
private:
    void failed(const Track &track);
    void rest();
    void hear(Kept::Heard what, bool beginning);
    /// Plays PIECES, which says the songs and where to begin, as soon as it has any. COMING is shown until then.
    void playSongs(const QVariantMap &coming, std::function<QList<Library::Piece>(int &from)> pieces, int from, bool mixed, const Kept::Heard &as = {});
    void begin(QList<Library::Piece> pieces, int from, const Kept::Heard &as);
    void forgetWaiting();
    stations::Station known(const QString &id) const;
    Library *m_library;
    Finder *m_finder;
    QPointer<Podcasts> m_podcasts;
    QPointer<Playlists> m_playlists;
    Kept m_kept;
    Marks m_marks;
    int m_marked = 0; // Where the place in an episode was written down last
    Deck m_deck;
    QSettings m_settings;
    QHash<QString, QStringList> m_known;
    QString m_country, m_kind, m_search;
    QList<stations::Station> m_list, m_played;
    bool m_looking = false, m_silent = false, m_hidden = false;
    int m_turn = 0, m_choice = 0;
    QString m_retried;       // This station was asked about already.
    QTimer m_rest, m_wait;
    std::function<void()> m_waiting; // For an album whose place is still being opened
    QVariantMap m_coming;            // What to show until then
};
