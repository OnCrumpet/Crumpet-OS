#include "sound.h"
#include "decide.h"
#include "night.h"
#include <PulseAudioQt/Card>
#include <PulseAudioQt/CardPort>
#include <PulseAudioQt/Context>
#include <PulseAudioQt/Port>
#include <PulseAudioQt/Server>
#include <PulseAudioQt/Sink>
#include <PulseAudioQt/Source>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QHash>
#include <QMap>
#include <QtMath>
#include <algorithm>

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
    connect(context, &Context::sourceAdded, this, &Sound::changed);
    connect(context, &Context::sourceRemoved, this, &Sound::changed);
    connect(context, &Context::sinkAdded, this, &Sound::arrived);
    const auto watchCard = [this](Card *card) {
        connect(card, &Card::activeProfileIndexChanged, this, &Sound::changed);
        connect(card, &Card::profilesChanged, this, &Sound::changed);
        // A cable that is plugged in changes only what a profile says about itself.
        const auto watchProfiles = [this, card] {
            const auto profiles = card->profiles();
            for (Profile *profile : profiles)
                connect(profile, &Profile::availabilityChanged, this, &Sound::changed, Qt::UniqueConnection);
        };
        connect(card, &Card::profilesChanged, this, watchProfiles);
        watchProfiles();
        Q_EMIT changed();
    };
    connect(context, &Context::cardAdded, this, watchCard);
    const auto cards = context->cards();
    for (Card *card : cards)
        watchCard(card);
    connect(context, &Context::cardRemoved, this, &Sound::changed);
    // If it is not there by then, it will not come. A cable that is plugged in much later is no answer.
    m_forgets.setSingleShot(true);
    m_forgets.setInterval(10000);
    connect(&m_forgets, &QTimer::timeout, this, [this] { m_asked.clear(); m_askedCard.clear(); });
    m_settles.setInterval(1000);
    connect(&m_settles, &QTimer::timeout, this, [this] {
        if (m_wanted >= 0 && !decide::volumeSettled(m_wanted, said(), ++m_waits))
            return;
        m_settles.stop();
        m_wanted = -1;
        Q_EMIT changed();
    });
    m_again.setSingleShot(true);
    connect(&m_again, &QTimer::timeout, this, [this, context] {
        if (context->state() == Context::State::Ready)
            m_patience = qMin(2 * m_patience, 300000);
        context->reconnectDaemon();
    });
    connect(context, &Context::stateChanged, this, &Sound::lookAgain);
    connect(context, &Context::autoConnectingChanged, this, &Sound::lookAgain);
    follow();
}

/// PulseAudioQt stops asking for the sound server after five tries, and when an answer takes longer
/// than half a minute, as on a slow device that has just started, it never asks that question again.
/// Without this the TV then said until its next start that nothing here can play sound.
void Sound::lookAgain()
{
    const auto *context = Context::instance();
    const auto state = context->state();
    const bool lost = state == Context::State::Failed || state == Context::State::Terminated || state == Context::State::Unconnected;
    // PipeWire always names an output, if only its stand-in.
    const bool answered = context->server()->defaultSink();
    if (answered)
        m_patience = 35000;
    m_again.stop();
    if (context->isAutoConnecting())
        return;
    if (lost)
        m_again.start(10000);
    else if (state == Context::State::Ready && !answered)
        m_again.start(m_patience);
}

void Sound::follow()
{
    Sink *sink = Context::instance()->server()->defaultSink();
    if (m_sink) {
        disconnect(m_sink, &Sink::volumeChanged, this, nullptr);
        disconnect(m_sink, &Sink::mutedChanged, this, nullptr);
    }
    // Without anything to play on, PipeWire has a stand-in that nobody hears.
    if (sink && (sink->name() == "auto_null"_L1 || Night::isPart(sink->name())))
        sink = nullptr;
    if (sink != m_sink)
        m_wanted = -1;
    m_sink = sink;
    if (sink) {
        connect(sink, &Sink::volumeChanged, this, &Sound::changed);
        connect(sink, &Sink::mutedChanged, this, &Sound::changed);
    }
    lookAgain();
    arrived();
    Q_EMIT changed();
}

bool Sound::hears() const
{
    // Every output is a source as well, which gives back what it plays.
    const auto sources = Context::instance()->sources();
    return std::any_of(sources.cbegin(), sources.cend(), [](const Source *source) { return !source->name().endsWith(u".monitor"_s) && !source->properties().contains(u"monitor.of"_s); });
}

bool Sound::works() const { return m_sink; }
int Sound::said() const { return m_sink ? qRound(100.0 * m_sink->volume() / PulseAudioQt::normalVolume()) : 0; }
int Sound::volume() const { return m_sink && m_wanted >= 0 ? m_wanted : said(); }
bool Sound::muted() const { return m_sink && m_sink->isMuted(); }

/// "pci-0000_00_1f.3 hdmi", for an output and for the way out of a card that leads to it.
static QString place(const QString &id)
{
    if (id.startsWith("alsa_card."_L1))
        return id.sliced(10);
    const auto cards = Context::instance()->cards();
    for (const Card *card : cards) {
        const auto profiles = card->profiles();
        for (const Profile *profile : profiles)
            for (const QString &way : decide::soundWays(profile->name()))
                if (decide::soundIs(id, card->name(), way))
                    return card->name().section(u'.', 1) + u' ' + way;
    }
    return id;
}

/// A card can have a plug for the TV and one for headphones, and use only one of them at a time.
/// The sound server then has an output for that one alone. These are all of them.
QList<Sound::Way> Sound::ways() const
{
    QList<Way> ways;
    const auto cards = Context::instance()->cards();
    for (Card *card : cards) {
        const auto profiles = card->profiles();
        QMap<QString, int> best;
        for (int at = 0; at < profiles.size(); at++) {
            const QStringList way = decide::soundWays(profiles.at(at)->name());
            // Where nothing is plugged in there is nothing to hear.
            if (way.size() != 1 || profiles.at(at)->availability() == Profile::Unavailable)
                continue;
            const auto known = best.constFind(way.first());
            if (known == best.constEnd() || profiles.at(*known)->priority() < profiles.at(at)->priority())
                best[way.first()] = at;
        }
        // ALSA gives every USB headset a digital way as well, which leads to the same place.
        if (card->name().startsWith("alsa_card.usb-"_L1) && best.contains(u"analog"_s))
            best.remove(u"iec958"_s);
        for (const auto &[way, at] : best.asKeyValueRange())
            ways << Way{card, at, way, card->name() + u' ' + way};
    }
    return ways;
}

/// Those that have no output now. While a card changes over, neither the old output is there nor the
/// new one: both are listed here then, or the remote would lose the line that it is on.
QList<Sound::Way> Sound::otherWays() const
{
    QList<Way> others = ways();
    const auto sinks = Context::instance()->sinks();
    others.removeIf([&](const Way &way) {
        return std::any_of(sinks.begin(), sinks.end(), [&](const Sink *sink) { return decide::soundIs(sink->name(), way.card->name(), way.way); });
    });
    return others;
}

QVariantList Sound::outputs() const
{
    QVariantList list;
    const auto sinks = Context::instance()->sinks();
    QHash<QString, int> times;
    const auto nameOf = [](const QString &from, const QString &own) {
        return from == "tv"_L1 ? tr("TV (HDMI)") : from == "headphones"_L1 ? tr("Headphones")
            : from == "digital"_L1 ? tr("Digital output") : from == "speakers"_L1 ? tr("Speakers") : own;
    };
    for (const Sink *sink : sinks) {
        if (sink->name() == "auto_null"_L1 || Night::isPart(sink->name()))
            continue;
        // "Jabra Link 370 Analog Stereo": what comes last is how it is used, not its name.
        QString own = sink->description();
        const QString use = sink->pulseProperties().value(u"device.profile.description"_s).toString();
        if (!use.isEmpty() && own.endsWith(u' ' + use))
            own.chop(use.size() + 1);
        const auto ports = sink->ports();
        const Port *port = sink->activePortIndex() < quint32(ports.size()) ? ports.at(sink->activePortIndex()) : nullptr;
        const QString from = decide::soundFrom(sink->name(), port ? port->name() : QString(), sink->formFactor());
        const QString name = nameOf(from, own);
        times[name]++;
        list << QVariantMap{{u"id"_s, sink->name()}, {u"name"_s, name}, {u"own"_s, sink->description()}, {u"used"_s, sink == m_sink}};
    }
    const auto others = otherWays();
    for (const Way &other : others) {
        const Profile *profile = other.card->profiles().at(other.profile);
        const auto ports = other.card->ports();
        const bool worn = std::any_of(ports.begin(), ports.end(), [](const CardPort *port) {
            return port->availability() == Profile::Available && port->name().contains("output-headphones"_L1);
        });
        const QString card = other.card->properties().value(u"device.description"_s).toString();
        const QString own = card + u' ' + profile->description().section(" + "_L1, 0, 0);
        const QString from = decide::soundFrom("alsa_output."_L1 + other.card->name().section(u'.', 1) + u'.' + other.way,
                                               worn && other.way == "analog"_L1 ? u"headphones"_s : QString(), QString());
        const QString name = nameOf(from, own);
        times[name]++;
        list << QVariantMap{{u"id"_s, other.id}, {u"name"_s, name}, {u"own"_s, own}, {u"used"_s, false}};
    }
    // In the same order whichever is switched on, or the list would jump under the remote.
    std::stable_sort(list.begin(), list.end(), [](const QVariant &one, const QVariant &other) {
        return place(one.toMap().value(u"id"_s).toString()) < place(other.toMap().value(u"id"_s).toString());
    });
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
    m_waits = 0;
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
    const QString changing = m_askedCard;
    m_asked = output;
    m_askedCard.clear();
    m_forgets.start();
    const auto all = ways();
    for (const Way &way : all)
        // An output of a card that is just changing over is about to go, so the card is told to come back.
        if (way.id == output || (way.card->name() == changing && decide::soundIs(output, changing, way.way))) {
            m_asked = way.way;
            m_askedCard = way.card->name();
            way.card->setActiveProfileIndex(way.profile);
            return;
        }
    arrived();
}

/// What was asked for may have been there already, or has just come.
void Sound::arrived()
{
    if (m_asked.isEmpty())
        return;
    auto *server = Context::instance()->server();
    const auto sinks = Context::instance()->sinks();
    for (Sink *sink : sinks) {
        if (m_askedCard.isEmpty() ? sink->name() != m_asked : !decide::soundIs(sink->name(), m_askedCard, m_asked))
            continue;
        if (server->defaultSink() != sink) {
            // It says so itself when that is done, and this is asked again.
            server->setDefaultSink(sink);
            return;
        }
        m_asked.clear();
        m_askedCard.clear();
        m_forgets.stop();
        Q_EMIT moved(sink->name());
        return;
    }
}

void Sound::pauseAll()
{
    const auto bus = QDBusConnection::sessionBus();
    const QStringList names = bus.interface()->registeredServiceNames();
    for (const QString &name : names)
        if (name.startsWith("org.mpris.MediaPlayer2."_L1))
            bus.asyncCall(QDBusMessage::createMethodCall(name, u"/org/mpris/MediaPlayer2"_s, u"org.mpris.MediaPlayer2.Player"_s, u"Pause"_s));
}
