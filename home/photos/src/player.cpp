#include "player.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFile>
#include <QVideoFrame>
#include <cstdio>

using namespace Qt::StringLiterals;

Player::Player(const QString &file, const QString &title, int turn) : m_file(file), m_title(title), m_turn(turn)
{
    connect(&m_steps, &Steps::go, this, &Player::go);
    connect(&m_steps, &Steps::lost, this, [this] {
        m_canStep = false;
        Q_EMIT stepsChanged();
    });
    if (QFile film(file); film.open(QIODevice::ReadOnly))
        m_canStep = Steps::finds(film.read(200));
    new MprisApp(this);
    new MprisPlayer(this);
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(u"/org/mpris/MediaPlayer2"_s, this);
    bus.registerService(u"org.mpris.MediaPlayer2.crumpetphotos.instance%1"_s.arg(QCoreApplication::applicationPid()));
}

QUrl Player::file() const
{
    return QUrl::fromLocalFile(m_file);
}

void Player::say(const QString &what)
{
    std::puts(what.toUtf8().constData());
    std::fflush(stdout);
}

void Player::watch(QVideoSink *sink)
{
    connect(sink, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame &picture) {
        if (!picture.isValid()) {
            m_steps.nothing();
            return;
        }
        m_steps.shown(picture.startTime(), picture.endTime());
        Q_EMIT pictured();
    });
}

void Player::setPlaying(bool playing)
{
    if (playing == m_playing)
        return;
    m_playing = playing;
    auto news = QDBusMessage::createSignal(u"/org/mpris/MediaPlayer2"_s, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s);
    news << u"org.mpris.MediaPlayer2.Player"_s << QVariantMap{{u"PlaybackStatus"_s, playing ? u"Playing"_s : u"Paused"_s}} << QStringList();
    QDBusConnection::sessionBus().send(news);
}
