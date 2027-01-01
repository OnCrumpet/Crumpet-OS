// What plays, for the rest of the system (MPRIS, https://specifications.freedesktop.org/mpris-spec/latest/):
// the quick menu shows it and stops it, and it pauses when the TV is turned off.
#pragma once
#include "radio.h"
#include <QCoreApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>

class RemoteApp : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ yes CONSTANT)
    Q_PROPERTY(bool CanRaise READ yes CONSTANT)
    Q_PROPERTY(bool HasTrackList READ no CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ entry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ none CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ none CONSTANT)
public:
    explicit RemoteApp(Radio *radio) : QDBusAbstractAdaptor(radio), m_radio(radio) {}
    bool yes() const { return true; }
    bool no() const { return false; }
    QString identity() const { return QCoreApplication::translate("", "Listen"); }
    QString entry() const { return QStringLiteral("io.github.oncrumpet.radio"); }
    QStringList none() const { return {}; }
public Q_SLOTS:
    void Quit() { QCoreApplication::quit(); }
    void Raise() { Q_EMIT m_radio->wanted(); }
private:
    Radio *m_radio;
};

class RemotePlayer : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(QVariantMap Metadata READ about)
    Q_PROPERTY(double Volume READ one)
    Q_PROPERTY(double Rate READ rate)
    Q_PROPERTY(double MinimumRate READ one)
    Q_PROPERTY(double MaximumRate READ one)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(bool CanGoNext READ next)
    Q_PROPERTY(bool CanGoPrevious READ previous)
    Q_PROPERTY(bool CanPlay READ any)
    Q_PROPERTY(bool CanPause READ any)
    Q_PROPERTY(bool CanSeek READ seeks)
    Q_PROPERTY(bool CanControl READ yes)
public:
    explicit RemotePlayer(Radio *radio) : QDBusAbstractAdaptor(radio), m_deck(radio->deck())
    {
        connect(m_deck, &Deck::changed, this, [this] {
            const QVariantMap now{{QStringLiteral("PlaybackStatus"), status()}, {QStringLiteral("Metadata"), about()}, {QStringLiteral("CanGoNext"), next()},
                {QStringLiteral("CanGoPrevious"), previous()}, {QStringLiteral("CanPlay"), any()}, {QStringLiteral("CanPause"), any()}, {QStringLiteral("CanSeek"), seeks()}, {QStringLiteral("Rate"), rate()}};
            if (now == m_told)
                return;
            m_told = now;
            auto news = QDBusMessage::createSignal(QStringLiteral("/org/mpris/MediaPlayer2"), QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("PropertiesChanged"));
            QDBusConnection::sessionBus().send(news << QStringLiteral("org.mpris.MediaPlayer2.Player") << now << QStringList());
        });
        connect(m_deck, &Deck::moved, this, [this] {
            // Only a leap is news. Whoever shows the time counts by itself.
            const int place = m_deck->place();
            if (qAbs(place - m_last) > 2)
                Q_EMIT Seeked(place * 1000000LL);
            m_last = place;
        });
    }
    QString status() const { return m_deck->state() == Deck::Nothing ? QStringLiteral("Stopped") : m_deck->state() == Deck::Paused ? QStringLiteral("Paused") : QStringLiteral("Playing"); }
    QVariantMap about() const
    {
        if (m_deck->state() == Deck::Nothing)
            return {};
        const Track &track = m_deck->track();
        const QString now = track.station ? m_deck->said() : QString();
        QVariantMap out{{QStringLiteral("mpris:trackid"), QVariant::fromValue(QDBusObjectPath(QStringLiteral("/io/github/oncrumpet/radio/%1").arg(m_deck->at())))},
            {QStringLiteral("xesam:title"), now.isEmpty() ? track.title : now}};
        if (const QString by = now.isEmpty() ? track.by : track.title; !by.isEmpty())
            out[QStringLiteral("xesam:artist")] = QStringList(by);
        if (!track.album.isEmpty())
            out[QStringLiteral("xesam:album")] = track.album;
        if (!track.station && m_deck->length())
            out[QStringLiteral("mpris:length")] = m_deck->length() * 1000000LL;
        return out;
    }
    double one() const { return 1; }
    /// Whoever shows the time has to count as fast.
    double rate() const { return m_deck->track().episode ? m_deck->speed() : 1; }
    qlonglong position() const { return m_deck->track().station ? 0 : m_deck->place() * 1000000LL; }
    bool next() const { return m_deck->hasNext(); }
    bool previous() const { return m_deck->hasPrevious(); }
    bool any() const { return m_deck->state() != Deck::Nothing; }
    bool seeks() const { return any() && !m_deck->track().station; }
    bool yes() const { return true; }
public Q_SLOTS:
    void Play() { m_deck->pause(false); }
    void Pause() { m_deck->pause(true); }
    void PlayPause() { m_deck->toggle(); }
    void Stop() { m_deck->pause(true); }
    void Next() { m_deck->step(1); }
    void Previous() { m_deck->previous(); }
    void Seek(qlonglong by) { m_deck->seek(int(m_deck->place() + by / 1000000)); }
    void SetPosition(const QDBusObjectPath &, qlonglong to) { m_deck->seek(int(to / 1000000)); }
Q_SIGNALS:
    void Seeked(qlonglong Position);
private:
    Deck *m_deck;
    QVariantMap m_told;
    int m_last = 0;
};
