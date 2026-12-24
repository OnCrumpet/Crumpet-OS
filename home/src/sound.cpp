#include "sound.h"
#include "decide.h"
#include <PulseAudioQt/Context>
#include <PulseAudioQt/Server>
#include <PulseAudioQt/Sink>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QtMath>

using namespace Qt::StringLiterals;
using namespace PulseAudioQt;

Sound::Sound(QObject *parent)
    : QObject(parent)
{
    Context::setApplicationId(u"io.github.oncrumpet.home"_s);
    auto *context = Context::instance();
    connect(context->server(), &Server::defaultSinkChanged, this, &Sound::follow);
    connect(context, &Context::sinkAdded, this, &Sound::changed);
    connect(context, &Context::sinkRemoved, this, &Sound::changed);
    follow();
}

void Sound::follow()
{
    Sink *sink = Context::instance()->server()->defaultSink();
    if (m_sink)
        disconnect(m_sink, nullptr, this, nullptr);
    // Without anything to play on, PipeWire has a stand-in that nobody hears.
    if (sink && sink->name() == "auto_null"_L1)
        sink = nullptr;
    m_sink = sink;
    if (sink) {
        connect(sink, &Sink::volumeChanged, this, &Sound::changed);
        connect(sink, &Sink::mutedChanged, this, &Sound::changed);
    }
    Q_EMIT changed();
}

bool Sound::works() const { return m_sink; }
int Sound::volume() const { return m_sink ? qRound(100.0 * m_sink->volume() / PulseAudioQt::normalVolume()) : 0; }
bool Sound::muted() const { return m_sink && m_sink->isMuted(); }

QVariantList Sound::outputs() const
{
    QVariantList list;
    const auto sinks = Context::instance()->sinks();
    for (const Sink *sink : sinks)
        list << QVariantMap{{u"id"_s, sink->name()}, {u"name"_s, sink->description()}, {u"used"_s, sink == m_sink}};
    return list;
}

void Sound::step(int by)
{
    if (m_sink) {
        m_sink->setVolume(qRound64(decide::volumeStep(volume(), by) / 100.0 * PulseAudioQt::normalVolume()));
        if (by > 0 && m_sink->isMuted())
            m_sink->setMuted(false);
    }
    Q_EMIT turned();
}

void Sound::set(int percent)
{
    if (!m_sink)
        return;
    m_sink->setVolume(qRound64(qBound(0, percent, 100) / 100.0 * PulseAudioQt::normalVolume()));
    if (percent > 0 && m_sink->isMuted())
        m_sink->setMuted(false);
}

void Sound::mute()
{
    if (m_sink)
        m_sink->setMuted(!m_sink->isMuted());
    Q_EMIT turned();
}

void Sound::use(const QString &output)
{
    const auto sinks = Context::instance()->sinks();
    for (Sink *sink : sinks)
        if (sink->name() == output)
            Context::instance()->server()->setDefaultSink(sink);
}

void Sound::pauseAll()
{
    const auto bus = QDBusConnection::sessionBus();
    const QStringList names = bus.interface()->registeredServiceNames();
    for (const QString &name : names)
        if (name.startsWith("org.mpris.MediaPlayer2."_L1))
            bus.asyncCall(QDBusMessage::createMethodCall(name, u"/org/mpris/MediaPlayer2"_s, u"org.mpris.MediaPlayer2.Player"_s, u"Pause"_s));
}
