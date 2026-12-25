// Shows what was sent. mpv does the work, in a program of its own that is locked in: films come
// from anyone who was let in, and a broken or evil one must not reach people's files.
#pragma once
#include "rules.h"
#include <QElapsedTimer>
#include <QLocalSocket>
#include <QObject>
#include <QProcess>
#include <QTimer>

class Cell;

class Player : public QObject
{
    Q_OBJECT
public:
    enum State { Idle, Loading, Playing, Paused };
    explicit Player(const QString &keys, const QString &sound, QObject *parent = nullptr);
    ~Player() override;

    void play(const Item &item);
    void pause(bool on);
    void seek(double to);
    void setVolume(double volume);
    void setMuted(bool muted);
    void setSpeed(double speed);
    /// Ends it. The window stays for a moment, in case the next picture comes.
    void stop();
    /// Closes the window at once.
    void close();

    State state() const { return m_state; }
    double at() const { return m_at; }
    double length() const { return m_length; }
    double volume() const { return m_volume; }
    double speed() const { return m_speed; }
    bool muted() const { return m_muted; }

    /// What the keys of a remote say (session/keys.conf), and that Back ended it.
    static constexpr auto okWord = "ok", backWord = "back", onWord = "on", farBackWord = "back-far", farOnWord = "on-far", repeatWord = "repeat";
    static constexpr int endedByHand = 7;
    /// The program and what it is given. The test looks at it.
    static QStringList command(const Item &item, const QString &keys, const QString &screen);
Q_SIGNALS:
    void changed();
    /// It played to its end.
    void finished();
    /// It could not be shown.
    void failed();
    /// Someone at the TV closed it, or it ended by itself.
    void closed();

protected:
    // The test has no screen, and puts itself in place of mpv.
    virtual bool begin(const Item &item);
    virtual void say(const QJsonArray &what);
    void hear(const QJsonObject &said);
    /// The program ended, with this code.
    void ended(int code);

private:
    void load(const Item &item);
    void press(const QString &key);
    void move(const QString &key, double by, const QString &text);
    void note(const QString &text, int milliseconds);
    void mark(double from, double to);
    void repeat();
    void asked(const QJsonObject &kept);
    QString words() const;
    QString part() const;
    void speak();
    void sayPart();
    void rest();
    /// It has a length to move in. A live screen and a picture have none.
    bool canSeek() const;
    void set(State state);
    bool openSound();
    void catchUp();

    const QString m_keys, m_sound;
    Cell *m_cell = nullptr;
    QProcess *m_process = nullptr;
    QProcess *m_sounds = nullptr;
    QLocalSocket *m_line = nullptr;
    QTimer m_lingers, m_starts;
    State m_state = Idle;
    Item m_item;
    bool m_knowsUp = false; ///< someone used it since the player started
    double m_from = -1; ///< where the part to repeat begins, if one was chosen
    double m_to = -1; ///< where it ends, while it is repeated
    double m_until = -1; ///< the end that someone chose, until mpv has said whether it can repeat that
    bool m_inPart = false;
    bool m_seekable = true; ///< its sender can send it from any place, not only from start to end
    QString m_came; ///< how the song was sent, such as "Sent as FLAC, 44.1 kHz, 16 bit"
    bool m_lasts = false; ///< the song has a length
    QString m_format; ///< and what mpv makes of it, such as "s16"
    double m_goal = 0; ///< where the arrows lead, which m_at reaches a little later
    QString m_lastKey;
    QElapsedTimer m_sinceKey;
    double m_at = 0, m_length = 0, m_volume = 1, m_speed = 1;
    bool m_muted = false, m_screen = false, m_loaded = false, m_open = false, m_hurries = false, m_paused = false;
};
