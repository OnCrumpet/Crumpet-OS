// Plays stations and songs, one list at a time. mpv does the work, in a program of its own behind a wall
// (cell.h): for a station or a podcast it may use the internet and sees no files, for songs it sees them and has no internet.
#pragma once
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>
#include <functional>

struct Track {
    bool station = false;
    QString id = {};      // Of the station, or the path in its place
    QString address = {}; // On the internet, or where the file is now
    QString title = {}, by = {}, album = {}, cover = {};
    int length = 0;  // Seconds, if somebody knows
    bool episode = false; // Of a podcast: it comes over the internet, and has a beginning and an end
    int from = 0;    // Where to begin, in seconds
};

class Deck : public QObject
{
    Q_OBJECT
public:
    enum State { Nothing, Opening, Playing, Paused };
    /// Makes what to put before mpv.
    using Wall = std::function<QStringList(const QStringList &folders, bool net)>;
    explicit Deck(Wall wall, QObject *parent = nullptr) : QObject(parent), m_wall(std::move(wall)) { m_again.setSingleShot(true); connect(&m_again, &QTimer::timeout, this, &Deck::load); }
    ~Deck() override { close(); }

    /// FOLDERS: where the songs are, for the wall.
    void play(const QList<Track> &tracks, int from, const QStringList &folders = {});
    void pause(bool is);
    void toggle() { pause(m_state != Paused); }
    /// By one. At the end of a list of stations comes the first again.
    void step(int by);
    void previous();
    void seek(int to);
    void stop();
    /// How fast an episode is played. Everything else goes as it was made.
    void setSpeed(double speed);
    double speed() const { return m_speed; }
    /// The address of this station changed. If it is the one that is on, it is tried once more.
    void renew(const QString &id, const QString &address);

    State state() const { return m_state; }
    const Track &track() const { static const Track none; return m_at >= 0 && m_at < m_tracks.size() ? m_tracks[m_at] : none; }
    int at() const { return m_at; }
    int count() const { return int(m_tracks.size()); }
    const QStringList &folders() const { return m_folders; }
    /// In an episode these go on and back within it.
    bool hasNext() const { return track().episode || m_at + 1 < m_tracks.size() || (m_tracks.size() > 1 && track().station); }
    bool hasPrevious() const { return !m_tracks.isEmpty() && (!track().station || m_tracks.size() > 1); }
    /// What the station says that it plays, if it says anything of use.
    QString said() const { return m_said; }
    int place() const { return m_place; }
    int length() const { return m_length > 0 ? m_length : track().length; }
    /// Before a station that stopped is tried again, in milliseconds.
    QList<int> waits{1000, 4000, 10000};
Q_SIGNALS:
    void changed();
    /// Only the place in the song.
    void moved();
    /// It is left here, or paused: to go on from there another time.
    void rested(const Track &track, int place, int length);
    /// This episode was heard to its end.
    void heard(const Track &track);
    /// The last song is over.
    void finished();
    /// It cannot be played, or stopped and did not come back. A station stays the one that is chosen.
    void failed(const Track &track);
    /// It plays, and nobody can hear it.
    void silent();
private:
    void load();
    void append();
    void begin(bool net);
    void close();
    void say(const QJsonArray &what, std::function<void(const QJsonObject &)> answered = {});
    void hear(const QJsonObject &said);
    void over(const QString &why);
    void set(State state) { m_state = state; Q_EMIT changed(); }
    void turn(int to);
    void rest();
    void clear();
    const Wall m_wall;
    QList<Track> m_tracks;
    QStringList m_folders;
    int m_at = -1, m_place = 0, m_began = 0, m_length = 0, m_tries = 0, m_bad = 0, m_asked = 0, m_turn = 0;
    State m_state = Nothing;
    QString m_said;
    QProcess *m_process = nullptr;
    QLocalSocket *m_line = nullptr;
    bool m_net = false, m_mute = false, m_toldMute = false;
    QStringList m_open; // The folders that mpv sees
    QHash<int, std::function<void(const QJsonObject &)>> m_answers;
    QHash<int, int> m_entries; // mpv's number of what is to come, and which of the list it is
    int m_entry = -1;
    QTimer m_again;
    double m_speed = 1;
};
