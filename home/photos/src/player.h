// What a playing video tells others: the app that started it, and through MPRIS the system, which
// pauses it when the TV is turned off and passes on the play key of a headset.
#pragma once
#include "steps.h"
#include <QDBusAbstractAdaptor>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QMediaMetaData>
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
    /// Where it begins, in milliseconds.
    Q_PROPERTY(qint64 start MEMBER m_start CONSTANT)
    /// Whether the app has one after this, and one before.
    Q_PROPERTY(bool next MEMBER m_next CONSTANT)
    Q_PROPERTY(bool previous MEMBER m_previous CONSTANT)
    /// Whether it can show one picture after another.
    Q_PROPERTY(bool steps READ steps NOTIFY stepsChanged)
    Q_PROPERTY(bool playing MEMBER m_playing WRITE setPlaying)
public:
    Player(const QString &file, const QString &title, int turn, qint64 start, const QByteArray &around);
    QUrl file() const;
    bool playing() const { return m_playing; }
    bool next() const { return m_next; }
    bool previous() const { return m_previous; }
    bool steps() const { return m_canStep; }
    QString title() const { return m_title; }
    void setPlaying(bool playing);
    /// One line for the app that started this.
    Q_INVOKABLE void say(const QString &what);
    /// How far the film is. The app hears of it now and then, and before the film ends.
    Q_INVOKABLE void at(qint64 place, qint64 duration);
    /// What to call one of several kinds of sound or subtitles: its language, in that language.
    Q_INVOKABLE QString called(const QMediaMetaData &track, int number) const;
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
    void tell();
    Steps m_steps;
    QString m_file, m_title;
    int m_turn;
    qint64 m_start, m_place = -1, m_duration = 0, m_told = -1;
    QElapsedTimer m_since;
    bool m_playing = false, m_canStep = true, m_next, m_previous;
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
    QString identity() const
    {
        // "Crumpet Photos", from io.github.oncrumpet.photos
        QString name = entry().section(u'.', -1);
        name[0] = name[0].toUpper();
        return QStringLiteral("Crumpet ") + name;
    }
    QString entry() const { return QGuiApplication::desktopFileName(); }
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
    Q_PROPERTY(bool CanGoNext READ next)
    Q_PROPERTY(bool CanGoPrevious READ previous)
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
    bool next() const { return m_player->next(); }
    bool previous() const { return m_player->previous(); }
public Q_SLOTS:
    void Play() { Q_EMIT m_player->play(); }
    void Pause() { Q_EMIT m_player->pause(); }
    void PlayPause() { m_player->playing() ? Pause() : Play(); }
    void Stop() { m_player->say(QStringLiteral("back")); }
    void Next() { if (next()) m_player->say(QStringLiteral("next")); }
    void Previous() { if (previous()) m_player->say(QStringLiteral("previous")); }
private:
    Player *m_player;
};
