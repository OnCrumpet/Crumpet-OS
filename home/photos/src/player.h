// What a playing video tells others: the app that started it, and through MPRIS the system, which
// pauses it when the TV is turned off and passes on the play key of a headset.
#pragma once
#include "steps.h"
#include <QDBusAbstractAdaptor>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
#include <QVideoSink>

class Player : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QUrl file READ file CONSTANT)
    Q_PROPERTY(QString title MEMBER m_title CONSTANT)
    Q_PROPERTY(int turn MEMBER m_turn CONSTANT)
    /// Whether it can show one picture after another.
    Q_PROPERTY(bool steps READ steps NOTIFY stepsChanged)
    Q_PROPERTY(bool playing MEMBER m_playing WRITE setPlaying)
public:
    Player(const QString &file, const QString &title, int turn);
    QUrl file() const;
    bool playing() const { return m_playing; }
    bool steps() const { return m_canStep; }
    QString title() const { return m_title; }
    void setPlaying(bool playing);
    /// One line for the app that started this.
    Q_INVOKABLE void say(const QString &what);
    /// Where the pictures of the film go.
    Q_INVOKABLE void watch(QVideoSink *sink);
    /// The next picture of a stopped film, or with -1 the one before.
    Q_INVOKABLE void step(int by, qint64 duration, bool held) { m_steps.step(by, duration, held); }
    Q_INVOKABLE void endSteps() { m_steps.stop(); }
Q_SIGNALS:
    void play();
    void pause();
    /// A picture is on the screen.
    void pictured();
    /// A step leads to this moment, in milliseconds.
    void go(qint64 place);
    void stepsChanged();
private:
    Steps m_steps;
    QString m_file, m_title;
    int m_turn;
    bool m_playing = false, m_canStep = true;
};

class MprisApp : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ yes CONSTANT)
    Q_PROPERTY(bool CanRaise READ no CONSTANT)
    Q_PROPERTY(bool HasTrackList READ no CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ entry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ none CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ none CONSTANT)
public:
    explicit MprisApp(Player *player) : QDBusAbstractAdaptor(player), m_player(player) {}
    bool yes() const { return true; }
    bool no() const { return false; }
    QString identity() const { return QStringLiteral("Crumpet Photos"); }
    QString entry() const { return QStringLiteral("io.github.oncrumpet.photos"); }
    QStringList none() const { return {}; }
public Q_SLOTS:
    void Quit() { m_player->say(QStringLiteral("back")); }
    void Raise() {}
private:
    Player *m_player;
};

class MprisPlayer : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(QVariantMap Metadata READ about)
    Q_PROPERTY(double Volume READ one)
    Q_PROPERTY(double Rate READ one)
    Q_PROPERTY(double MinimumRate READ one)
    Q_PROPERTY(double MaximumRate READ one)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(bool CanGoNext READ yes)
    Q_PROPERTY(bool CanGoPrevious READ yes)
    Q_PROPERTY(bool CanPlay READ yes)
    Q_PROPERTY(bool CanPause READ yes)
    Q_PROPERTY(bool CanSeek READ no)
    Q_PROPERTY(bool CanControl READ yes)
public:
    explicit MprisPlayer(Player *player) : QDBusAbstractAdaptor(player), m_player(player) {}
    QString status() const { return m_player->playing() ? QStringLiteral("Playing") : QStringLiteral("Paused"); }
    QVariantMap about() const { return {{QStringLiteral("xesam:title"), m_player->title()}}; }
    double one() const { return 1; }
    qlonglong position() const { return 0; }
    bool yes() const { return true; }
    bool no() const { return false; }
public Q_SLOTS:
    void Play() { Q_EMIT m_player->play(); }
    void Pause() { Q_EMIT m_player->pause(); }
    void PlayPause() { m_player->playing() ? Pause() : Play(); }
    void Stop() { m_player->say(QStringLiteral("back")); }
    void Next() { m_player->say(QStringLiteral("next")); }
    void Previous() { m_player->say(QStringLiteral("previous")); }
private:
    Player *m_player;
};
