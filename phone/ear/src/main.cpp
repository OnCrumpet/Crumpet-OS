// crumpet-ear: during a call the screen goes off at the ear and comes back after. ear.h decides, and here is what it
// hears: ModemManager's calls, the loudspeaker as callaudiod has it, the sensor through iio-sensor-proxy, and the screen.
#include "ear.h"
#include <KScreenDpms/Dpms>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QMap>
#include <QTimer>

using namespace Qt::StringLiterals;

static const auto properties = u"org.freedesktop.DBus.Properties"_s;
static const auto modems = u"org.freedesktop.ModemManager1"_s, callInterface = u"org.freedesktop.ModemManager1.Call"_s, voice = u"org.freedesktop.ModemManager1.Modem.Voice"_s;
static const auto sensor = u"net.hadess.SensorProxy"_s, sensorPath = u"/net/hadess/SensorProxy"_s;
static const auto audio = u"org.mobian_project.CallAudio"_s, audioPath = u"/org/mobian_project/CallAudio"_s;

// MMCallState
enum { Unknown, Dialing, RingingOut, RingingIn, Active, Held, Waiting, Terminated };

class Watch : public QObject, protected QDBusContext
{
    Q_OBJECT
public:
    Watch()
    {
        m_clock.start();
        m_later.setSingleShot(true);
        connect(&m_later, &QTimer::timeout, this, [this] { act(m_ear.later(now())); });
        connect(&m_dpms, &KScreen::Dpms::modeChanged, this, [this](KScreen::Dpms::Mode mode) { act(m_ear.screen(mode == KScreen::Dpms::On, now())); });

        auto system = QDBusConnection::systemBus(), session = QDBusConnection::sessionBus();
        system.connect(modems, {}, voice, u"CallAdded"_s, this, SLOT(callAdded(QDBusObjectPath)));
        system.connect(modems, {}, voice, u"CallDeleted"_s, this, SLOT(callDeleted(QDBusObjectPath)));
        system.connect(modems, {}, callInterface, u"StateChanged"_s, this, SLOT(callChanged(int, int, uint)));
        system.connect(sensor, sensorPath, properties, u"PropertiesChanged"_s, this, SLOT(sensorChanged(QString, QVariantMap, QStringList)));
        session.connect(audio, audioPath, properties, u"PropertiesChanged"_s, this, SLOT(audioChanged(QString, QVariantMap, QStringList)));

        auto *there = new QDBusServiceWatcher(this);
        there->setConnection(system);
        there->setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
        there->addWatchedService(modems);
        there->addWatchedService(sensor);
        connect(there, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &name, const QString &, const QString &owner) {
            if (name == modems) { // It takes its calls along.
                m_calls.clear();
                calls();
                if (!owner.isEmpty())
                    findCalls();
            } else if (std::exchange(m_heard, false)) {
                act(m_ear.near(std::nullopt, now()));
                m_lost = true;
            } else if (m_lost && !owner.isEmpty()) {
                // Only asked again when it is back by itself. Asking starts it, and where there is no sensor it stops at once.
                m_lost = m_claimed = false;
                claim(m_ear.wanted());
            }
        });
        findCalls();
    }

private Q_SLOTS:
    void callAdded(const QDBusObjectPath &path) { ask(path.path()); }
    void callDeleted(const QDBusObjectPath &path)
    {
        m_calls.remove(path.path());
        calls();
    }
    void callChanged(int, int state, uint) { callIs(message().path(), state); }
    void sensorChanged(const QString &, const QVariantMap &changed, const QStringList &)
    {
        if (m_claimed && changed.contains(u"ProximityNear"_s))
            act(m_ear.near(changed[u"ProximityNear"_s].toBool(), now()));
    }
    void audioChanged(const QString &, const QVariantMap &changed, const QStringList &)
    {
        if (changed.contains(u"SpeakerState"_s))
            act(m_ear.loud(changed[u"SpeakerState"_s].toUInt() == 1, now()));
    }

private:
    Ear::Time now() const { return Ear::Time(m_clock.elapsed()); }

    /// `then` gets the property, or nothing at all if there was no answer.
    template<typename Then>
    void get(const QDBusConnection &bus, const QString &service, const QString &path, const QString &interface, const QString &name, Then then)
    {
        auto message = QDBusMessage::createMethodCall(service, path, properties, u"Get"_s);
        message << interface << name;
        message.setAutoStartService(false);
        auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(message), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, then] {
            const QDBusPendingReply<QDBusVariant> reply = *watcher;
            then(reply.isError() ? QVariant() : reply.value().variant());
            watcher->deleteLater();
        });
    }

    /// Those that were there before this program was.
    void findCalls()
    {
        auto message = QDBusMessage::createMethodCall(modems, u"/org/freedesktop/ModemManager1"_s, u"org.freedesktop.DBus.ObjectManager"_s, u"GetManagedObjects"_s);
        message.setAutoStartService(false);
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
            watcher->deleteLater();
            if (watcher->isError())
                return;
            QMap<QDBusObjectPath, QMap<QString, QVariantMap>> all;
            watcher->reply().arguments().constFirst().value<QDBusArgument>() >> all;
            for (const auto &modem : std::as_const(all))
                for (const auto &path : qdbus_cast<QList<QDBusObjectPath>>(modem[voice][u"Calls"_s]))
                    ask(path.path());
        });
    }
    void ask(const QString &path)
    {
        get(QDBusConnection::systemBus(), modems, path, callInterface, u"State"_s, [this, path](const QVariant &state) { if (state.isValid()) callIs(path, state.toInt()); });
    }
    void callIs(const QString &path, int state)
    {
        if ((state == RingingIn || state == Waiting) && m_calls.value(path) != state)
            m_ear.rings(now());
        if (state == Terminated)
            m_calls.remove(path);
        else
            m_calls[path] = state;
        calls();
    }
    void calls()
    {
        bool talking = false;
        for (const int state : std::as_const(m_calls))
            talking |= state == Dialing || state == RingingOut || state == Active || state == Held;
        // No answer is no loudspeaker: what was so in the last call must not keep the screen on in this one.
        if (talking && !m_talking)
            get(QDBusConnection::sessionBus(), audio, audioPath, audio, u"SpeakerState"_s, [this](const QVariant &loud) { act(m_ear.loud(loud.toUInt() == 1, now())); });
        m_talking = talking;
        act(m_ear.talking(talking, now()));
    }

    void act(Ear::Do what)
    {
        if (what != Ear::Nothing)
            m_dpms.switchMode(what == Ear::On ? KScreen::Dpms::On : KScreen::Dpms::Off);
        if (const auto due = m_ear.due())
            m_later.start(std::max(Ear::Time(0), *due - now()));
        else
            m_later.stop();
        claim(m_ear.wanted());
    }
    /// The sensor only works while somebody wants it.
    void claim(bool wanted)
    {
        if (wanted == m_claimed)
            return;
        m_claimed = wanted;
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(
            QDBusMessage::createMethodCall(sensor, sensorPath, sensor, wanted ? u"ClaimProximity"_s : u"ReleaseProximity"_s)), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, wanted] {
            watcher->deleteLater();
            if (watcher->isError()) {
                qWarning("The proximity sensor: %s", qPrintable(watcher->error().message()));
                return;
            }
            m_heard = wanted && m_claimed;
            if (m_heard) // It tells changes by itself, and this is how it starts.
                get(QDBusConnection::systemBus(), sensor, sensorPath, sensor, u"ProximityNear"_s, [this](const QVariant &near) {
                    if (m_claimed && near.isValid())
                        act(m_ear.near(near.toBool(), now()));
                });
        });
    }

    Ear m_ear;
    KScreen::Dpms m_dpms;
    QElapsedTimer m_clock;
    QTimer m_later;
    QMap<QString, int> m_calls;
    bool m_talking = false;
    bool m_claimed = false, m_heard = false, m_lost = false; // the sensor: asked for, answered, and gone since
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-ear"_s);
    app.setQuitOnLastWindowClosed(false);
    Watch watch;
    return app.exec();
}
#include "main.moc"
