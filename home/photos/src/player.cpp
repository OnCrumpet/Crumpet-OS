#include "player.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFile>
#include <QLocale>
#include <QVideoFrame>
#include <cstdio>

using namespace Qt::StringLiterals;

Player::Player(const QString &file, const QString &title, int turn, qint64 start, const QByteArray &around) : m_file(file), m_title(title), m_turn(turn), m_start(start), m_next(around == "both" || around == "next"), m_previous(around == "both" || around == "previous")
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

static void line(const QByteArray &what)
{
    std::puts(what.constData());
    std::fflush(stdout);
}

void Player::at(qint64 place, qint64 duration)
{
    m_place = place;
    m_duration = duration;
    if (m_since.isValid() && m_since.elapsed() < 10000)
        return;
    m_since.start();
    tell();
}

void Player::tell()
{
    if (m_place == m_told || m_duration <= 0)
        return;
    m_told = m_place;
    line("at " + QByteArray::number(m_place) + ' ' + QByteArray::number(m_duration));
}

QString Player::called(const QMediaMetaData &track, int number) const
{
    const auto language = track.value(QMediaMetaData::Language).value<QLocale::Language>();
    const QString title = track.stringValue(QMediaMetaData::Title);
    // The film says no country, and Qt would name one: "American English".
    QString name = language == QLocale::English ? u"English"_s : language == QLocale::Spanish ? u"Español"_s : language == QLocale::Chinese ? u"中文"_s
        : language == QLocale::AnyLanguage || language == QLocale::C ? QString() : QLocale(language).nativeLanguageName();
    if (name.isEmpty())
        return title.isEmpty() ? QString::number(number) : title;
    name[0] = name[0].toUpper();
    return title.isEmpty() ? name : name + u" (" + title + u')';
}

void Player::say(const QString &what)
{
    if (what != "shown"_L1)
        tell();
    line(what.toUtf8());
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
