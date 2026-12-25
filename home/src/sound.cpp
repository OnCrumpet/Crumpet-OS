#include "sound.h"
#include "decide.h"
#include <PulseAudioQt/Context>
#include <PulseAudioQt/Port>
#include <PulseAudioQt/Server>
#include <PulseAudioQt/Sink>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QHash>
#include <QtMath>

using namespace Qt::StringLiterals;
using namespace PulseAudioQt;

Sound::Sound(QObject *parent)
    : QObject(parent)
{
    Context::setApplicationId(u"io.github.oncrumpet.home"_s);
    auto *context = Context::instance();
    connect(context->server(), &Server::defaultSinkChanged, this, &Sound::follow);
    // Plugging in headphones changes what an output is called.
    const auto watch = [this](Sink *sink) {
        connect(sink, &Sink::activePortIndexChanged, this, &Sound::changed);
        Q_EMIT changed();
    };
    connect(context, &Context::sinkAdded, this, watch);
    const auto sinks = context->sinks();
    for (Sink *sink : sinks)
        watch(sink);
    connect(context, &Context::sinkRemoved, this, &Sound::changed);
    m_settles.setSingleShot(true);
    m_settles.setInterval(1000);
    connect(&m_settles, &QTimer::timeout, this, [this] {
        m_wanted = -1;
        Q_EMIT changed();
    });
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
    if (sink != m_sink)
        m_wanted = -1;
    m_sink = sink;
    if (sink) {
        connect(sink, &Sink::volumeChanged, this, &Sound::changed);
        connect(sink, &Sink::mutedChanged, this, &Sound::changed);
    }
    Q_EMIT changed();
}

bool Sound::works() const { return m_sink; }
int Sound::volume() const { return !m_sink ? 0 : m_wanted >= 0 ? m_wanted : qRound(100.0 * m_sink->volume() / PulseAudioQt::normalVolume()); }
bool Sound::muted() const { return m_sink && m_sink->isMuted(); }

QVariantList Sound::outputs() const
{
    QVariantList list;
    const auto sinks = Context::instance()->sinks();
    QHash<QString, int> times;
    for (const Sink *sink : sinks) {
        // "Jabra Link 370 Analog Stereo": what comes last is how it is used, not its name.
        QString own = sink->description();
        const QString use = sink->pulseProperties().value(u"device.profile.description"_s).toString();
        if (!use.isEmpty() && own.endsWith(u' ' + use))
            own.chop(use.size() + 1);
        const auto ports = sink->ports();
        const Port *port = sink->activePortIndex() < quint32(ports.size()) ? ports.at(sink->activePortIndex()) : nullptr;
        const QString from = decide::soundFrom(sink->name(), port ? port->name() : QString(), sink->formFactor());
        const QString name = from == "tv"_L1 ? tr("TV (HDMI)") : from == "headphones"_L1 ? tr("Headphones")
            : from == "digital"_L1 ? tr("Digital output") : from == "speakers"_L1 ? tr("Speakers") : own;
        times[name]++;
        list << QVariantMap{{u"id"_s, sink->name()}, {u"name"_s, name}, {u"own"_s, sink->description()}, {u"used"_s, sink == m_sink}};
    }
    // Two of a kind are told apart by the names the system has for them.
    for (QVariant &one : list) {
        QVariantMap map = one.toMap();
        if (times.value(map.value(u"name"_s).toString()) < 2)
            map.remove(u"own"_s);
        one = map;
    }
    return list;
}

void Sound::want(int percent)
{
    m_wanted = percent;
    m_settles.start();
    m_sink->setVolume(qRound64(percent / 100.0 * PulseAudioQt::normalVolume()));
    Q_EMIT changed();
}

void Sound::step(int by)
{
    if (m_sink) {
        want(decide::volumeStep(volume(), by));
        if (by > 0 && m_sink->isMuted())
            m_sink->setMuted(false);
    }
    Q_EMIT turned();
}

void Sound::set(int percent)
{
    if (!m_sink)
        return;
    want(qBound(0, percent, 100));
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
