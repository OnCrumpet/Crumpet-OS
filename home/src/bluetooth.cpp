#include "bluetooth.h"
#include "decide.h"
#include <BluezQt/Adapter>
#include <BluezQt/Battery>
#include <BluezQt/InitManagerJob>
#include <BluezQt/Request>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>

using namespace Qt::StringLiterals;
using BluezQt::DevicePtr;

/// Someone may have to look for a code and type it. BlueZ itself waits a minute for that.
static constexpr int patience = 70000;

/// BluezQt has the same, but it stops waiting after 25 seconds.
static QDBusPendingCallWatcher *ask(const DevicePtr &device, const QString &what, QObject *parent)
{
    const auto call = QDBusMessage::createMethodCall(u"org.bluez"_s, device->ubi(), u"org.bluez.Device1"_s, what);
    return new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call, patience + 5000), parent);
}

/// What BlueZ asks while a device is being paired. Only for the one the person chose: anyone
/// near could ask for the rest.
class Bluetooth::Agent : public BluezQt::Agent
{
public:
    explicit Agent(Bluetooth *of) : BluezQt::Agent(of), m_of(of) {}
    QDBusObjectPath objectPath() const override { return QDBusObjectPath(u"/io/github/oncrumpet/home/bluetooth"_s); }
    // It can show a code, say yes or no, and type.
    Capability capability() const override { return DisplayYesNo; }

    void requestPinCode(DevicePtr device, const BluezQt::Request<QString> &request) override
    {
        if (chosen(device))
            ask(u"code"_s, device, {}, [request](const QString &text) { text.isEmpty() ? request.reject() : request.accept(text); });
        else
            request.reject();
    }
    void requestPasskey(DevicePtr device, const BluezQt::Request<quint32> &request) override
    {
        if (chosen(device))
            ask(u"code"_s, device, {}, [request](const QString &text) {
                bool number = false;
                const quint32 key = text.toUInt(&number);
                number ? request.accept(key) : request.reject();
            });
        else
            request.reject();
    }
    void requestConfirmation(DevicePtr device, const QString &passkey, const BluezQt::Request<> &request) override
    {
        if (chosen(device))
            ask(u"same"_s, device, passkey, [request](const QString &text) { text.isEmpty() ? request.reject() : request.accept(); });
        else
            request.reject();
    }
    void displayPinCode(DevicePtr device, const QString &code) override
    {
        if (chosen(device))
            ask(u"type"_s, device, code, {});
    }
    void displayPasskey(DevicePtr device, const QString &passkey, const QString &entered) override
    {
        // It comes again with every digit that was typed.
        if (chosen(device) && (entered.isEmpty() || entered == "0"_L1))
            ask(u"type"_s, device, passkey, {});
    }
    void requestAuthorization(DevicePtr device, const BluezQt::Request<> &request) override
    {
        chosen(device) ? request.accept() : request.reject();
    }
    void authorizeService(DevicePtr device, const QString &, const BluezQt::Request<> &request) override
    {
        chosen(device) || (device->isPaired() && (device->isTrusted() || m_of->m_proving == device->ubi())) ? request.accept() : request.reject();
    }
    void cancel() override { ask({}, {}, {}, {}); }

private:
    bool chosen(const DevicePtr &device) const { return device && m_of->m_busy == device->ubi(); }
    void ask(const QString &kind, const DevicePtr &device, const QString &code, const std::function<void(const QString &)> &then)
    {
        m_of->m_answer = then;
        Q_EMIT m_of->asks(kind, device ? device->friendlyName() : QString(), code);
    }
    Bluetooth *m_of;
};

Bluetooth::Bluetooth(QObject *parent)
    : QObject(parent)
    , m_agent(new Agent(this))
{
    // Signal strengths change all the time, and many devices at once.
    m_soon.setSingleShot(true);
    m_soon.setInterval(300);
    connect(&m_soon, &QTimer::timeout, this, &Bluetooth::read);
    m_patience.setSingleShot(true);
    m_patience.setInterval(patience);
    connect(&m_patience, &QTimer::timeout, this, [this] { finish(tr("It took too long.")); });
    const auto soon = [this] { if (!m_soon.isActive()) m_soon.start(); };
    using BluezQt::Manager;
    connect(&m_manager, &Manager::operationalChanged, this, [this, soon](bool works) {
        // Every time its service starts, it has to be told again.
        if (works)
            m_manager.registerAgent(m_agent);
        soon();
    });
    connect(&m_manager, &Manager::bluetoothBlockedChanged, this, soon);
    connect(&m_manager, &Manager::adapterAdded, this, soon);
    connect(&m_manager, &Manager::adapterRemoved, this, soon);
    connect(&m_manager, &Manager::adapterChanged, this, soon);
    connect(&m_manager, &Manager::deviceAdded, this, soon);
    connect(&m_manager, &Manager::deviceChanged, this, soon);
    connect(&m_manager, &Manager::deviceRemoved, this, [this, soon](const DevicePtr &device) {
        if (device->ubi() == m_busy)
            finish(tr("It is not there any more."));
        soon();
    });
    auto *start = m_manager.init();
    connect(start, &BluezQt::InitManagerJob::result, this, [this, soon] {
        if (m_manager.isOperational()) {
            m_manager.registerAgent(m_agent);
            // For what is paired later without us, as a keyboard that was typed on.
            m_manager.requestDefaultAgent(m_agent);
        }
        soon();
    });
    start->start();
}

Bluetooth::~Bluetooth()
{
    m_manager.unregisterAgent(m_agent);
}

DevicePtr Bluetooth::find(const QString &id) const
{
    return m_manager.deviceForUbi(id);
}

void Bluetooth::read()
{
    // Turned off, some disappear altogether, and could not be turned on again.
    m_able = !m_manager.adapters().isEmpty() || m_manager.isBluetoothBlocked();
    m_on = m_manager.usableAdapter() && !m_manager.isBluetoothBlocked();
    m_devices.clear();
    struct Line { int place; QString name; QVariantMap map; };
    QList<Line> lines;
    const auto all = m_on ? m_manager.devices() : QList<DevicePtr>();
    for (const DevicePtr &device : all) {
        // Most of what is in the air at home says no name, and nobody would know what it is.
        if (!device->isPaired() && device->remoteName().isEmpty())
            continue;
        const auto kind = decide::bluetoothKind(device->icon(), device->appearance(), device->uuids());
        const auto battery = device->battery();
        const bool useful = kind != decide::Kind::Other;
        lines << Line{device->isConnected() && device->isPaired() ? 0 : device->isPaired() ? 1 : useful ? 2 : 3, device->friendlyName(), {
            {u"id"_s, device->ubi()},
            {u"name"_s, device->friendlyName()},
            {u"sign"_s, decide::signOf(kind)},
            {u"paired"_s, device->isPaired()},
            {u"trusted"_s, device->isTrusted()},
            {u"connected"_s, device->isConnected()},
            {u"battery"_s, battery ? battery->percentage() : -1},
            {u"useful"_s, useful},
            {u"steers"_s, kind == decide::Kind::Remote || kind == decide::Kind::Controller || kind == decide::Kind::Keyboard},
        }};
    }
    // Not by strength: the list would move under the person's thumb.
    std::sort(lines.begin(), lines.end(), [](const Line &a, const Line &b) { return std::tie(a.place, a.name) < std::tie(b.place, b.name); });
    for (const Line &line : std::as_const(lines))
        m_devices << line.map;
    settle();
    Q_EMIT changed();
}

/// Searches when it should, and not otherwise. Pairing often fails while a search goes on.
void Bluetooth::settle()
{
    const auto adapter = m_manager.usableAdapter();
    if (!adapter)
        return;
    const bool search = m_looking && m_busy.isEmpty();
    if (search != adapter->isDiscovering())
        search ? adapter->startDiscovery() : adapter->stopDiscovery();
}

void Bluetooth::look(bool looking)
{
    m_looking = looking;
    settle();
}

void Bluetooth::turn(bool on)
{
    // The system remembers this through a restart, and airplane modes use the same.
    m_manager.setBluetoothBlocked(!on);
    if (on)
        QTimer::singleShot(400, this, [this] {
            const auto adapters = m_manager.adapters();
            for (const auto &adapter : adapters)
                adapter->setPowered(true);
        });
    else
        giveUp();
}

void Bluetooth::connectTo(const QString &id, bool trusted)
{
    const DevicePtr device = find(id);
    if (!device || !m_busy.isEmpty())
        return;
    m_busy = id;
    m_trust = trusted;
    m_proving = trusted ? QString() : id;
    m_patience.start();
    settle();
    Q_EMIT changed();
    if (device->isPaired()) {
        connectNow(device);
        return;
    }
    m_pairing = true;
    auto *call = ask(device, u"Pair"_s, this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, device, call] {
        call->deleteLater();
        if (m_busy != device->ubi() || !m_pairing)
            return;
        const QString error = call->isError() ? call->error().name() : QString();
        if (!error.isEmpty() && !error.endsWith(".AlreadyExists"_L1)) {
            finish(error.contains(".Authentication"_L1) && !error.endsWith("Timeout"_L1) ? tr("The device refused, the code was wrong, or it took longer than half a minute.")
                                                                                       : tr("It did not answer. Is it still ready to pair, and near?"));
            return;
        }
        m_pairing = false;
        Q_EMIT asks({}, {}, {});
        // So that it may connect by itself from now on, as when a controller is turned on.
        if (m_trust)
            device->setTrusted(true);
        connectNow(device);
    });
}

void Bluetooth::trust(const QString &id)
{
    if (const auto device = find(id))
        device->setTrusted(true);
    m_proving.clear();
}

void Bluetooth::connectNow(const DevicePtr &device)
{
    auto *call = ask(device, u"Connect"_s, this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, device, call] {
        call->deleteLater();
        if (m_busy == device->ubi() && !m_pairing)
            finish(call->isError() && !device->isConnected() ? tr("It did not answer. Is it on, and near?") : QString());
    });
}

/// Without a reason, it worked or the person stopped it. Whatever still goes on is ended.
void Bluetooth::finish(const QString &why)
{
    const DevicePtr device = find(m_busy);
    m_busy.clear();
    answer({});
    if (std::exchange(m_pairing, false) && device)
        device->cancelPairing();
    m_patience.stop();
    m_soon.start();
    Q_EMIT asks({}, {}, {});
    Q_EMIT changed();
    if (!why.isEmpty())
        Q_EMIT couldNotConnect(device ? device->friendlyName() : tr("The device"), why);
}

void Bluetooth::giveUp()
{
    if (m_busy.isEmpty())
        return;
    if (const DevicePtr device = find(m_busy); device && !m_pairing)
        device->disconnectFromDevice();
    finish();
}

void Bluetooth::answer(const QString &text)
{
    if (const auto then = std::exchange(m_answer, {}))
        then(text);
}

void Bluetooth::disconnectFrom(const QString &id)
{
    if (const auto device = find(id))
        device->disconnectFromDevice();
}

void Bluetooth::forget(const QString &id)
{
    if (id == m_busy)
        giveUp();
    if (id == m_proving)
        m_proving.clear();
    if (const auto device = find(id))
        device->adapter()->removeDevice(device);
}
