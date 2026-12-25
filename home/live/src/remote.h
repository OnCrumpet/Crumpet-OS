// What plays, for the rest of the system (MPRIS): the quick menu shows it, and it pauses when the TV is
// turned off.
#pragma once
#include "live.h"
#include <QCoreApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>

class RemoteApp : public QDBusAbstractAdaptor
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
    explicit RemoteApp(Live *live) : QDBusAbstractAdaptor(live) {}
    bool yes() const { return true; }
    bool no() const { return false; }
    QString identity() const { return QStringLiteral("Live TV"); }
    QString entry() const { return QStringLiteral("io.github.oncrumpet.live"); }
    QStringList none() const { return {}; }
public Q_SLOTS:
    void Quit() { QCoreApplication::quit(); }
    void Raise() {}
};

class RemotePlayer : public QDBusAbstractAdaptor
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
    explicit RemotePlayer(Live *live) : QDBusAbstractAdaptor(live), m_live(live)
    {
        const auto tell = [this] {
            const QVariantMap now{{QStringLiteral("PlaybackStatus"), status()}, {QStringLiteral("Metadata"), about()}};
            if (now == m_told)
                return;
            m_told = now;
            auto news = QDBusMessage::createSignal(QStringLiteral("/org/mpris/MediaPlayer2"), QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("PropertiesChanged"));
            QDBusConnection::sessionBus().send(news << QStringLiteral("org.mpris.MediaPlayer2.Player") << now << QStringList());
        };
        connect(live, &Live::changed, this, tell);
        connect(live, &Live::newsChanged, this, tell);
    }
    QString status() const { return !m_live->started() ? QStringLiteral("Stopped") : m_live->playing() ? QStringLiteral("Playing") : QStringLiteral("Paused"); }
    QVariantMap about() const { return {{QStringLiteral("xesam:title"), m_live->title()}}; }
    double one() const { return 1; }
    qlonglong position() const { return 0; }
    bool yes() const { return true; }
    bool no() const { return false; }
public Q_SLOTS:
    void Play() { m_live->pause(false); }
    void Pause() { m_live->pause(true); }
    void PlayPause() { m_live->pause(m_live->playing()); }
    void Stop() { m_live->pause(true); }
    void Next() { m_live->step(1); }
    void Previous() { m_live->step(-1); }
private:
    Live *m_live;
    QVariantMap m_told;
};
