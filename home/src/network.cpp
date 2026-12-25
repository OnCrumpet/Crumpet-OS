#include "network.h"
#include "decide.h"
#include <NetworkManagerQt/ActiveConnection>
#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/Manager>
#include <NetworkManagerQt/Settings>
#include <NetworkManagerQt/WirelessDevice>
#include <NetworkManagerQt/WirelessSecuritySetting>
#include <NetworkManagerQt/WirelessSetting>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>

using namespace Qt::StringLiterals;
namespace NM = NetworkManager;

static NM::WirelessDevice::Ptr wifi()
{
    const auto devices = NM::networkInterfaces();
    for (const auto &device : devices)
        if (device->type() == NM::Device::Wifi && device->managed())
            return device.objectCast<NM::WirelessDevice>();
    return {};
}

static decide::Join joinBy(const NM::AccessPoint::Ptr &point)
{
    const auto flags = point->wpaFlags() | point->rsnFlags();
    return decide::joinBy({
        .locked = point->capabilities().testFlag(NM::AccessPoint::Privacy) || flags,
        .psk = flags.testFlag(NM::AccessPoint::KeyMgmtPsk),
        .sae = flags.testFlag(NM::AccessPoint::KeyMgmtSAE),
        .owe = flags.testFlag(NM::AccessPoint::KeyMgmtOWE),
        .oweToo = flags.testFlag(NM::AccessPoint::KeyMgmtOWETM),
    });
}

static NM::Connection::Ptr knownAs(const QString &name)
{
    const auto all = NM::listConnections();
    for (const auto &connection : all)
        if (const auto setting = connection->settings()->setting(NM::Setting::Wireless).dynamicCast<NM::WirelessSetting>();
            setting && QString::fromUtf8(setting->ssid()) == name)
            return connection;
    return {};
}

Network::Network(QObject *parent)
    : QObject(parent)
{
    // Many things change together, and signal strengths all the time.
    m_soon.setSingleShot(true);
    m_soon.setInterval(250);
    connect(&m_soon, &QTimer::timeout, this, &Network::read);
    // Joining takes seconds. Whatever happens to it, the person can choose again after this.
    m_patience.setSingleShot(true);
    m_patience.setInterval(75000);
    connect(&m_patience, &QTimer::timeout, this, [this] { failed(tr("The network did not answer."), false); });
    const auto soon = [this] { if (!m_soon.isActive()) m_soon.start(); };
    auto *news = NM::notifier();
    connect(news, &NM::Notifier::statusChanged, this, soon);
    connect(news, &NM::Notifier::primaryConnectionChanged, this, soon);
    connect(news, &NM::Notifier::activeConnectionsChanged, this, soon);
    connect(news, &NM::Notifier::wirelessEnabledChanged, this, soon);
    connect(news, &NM::Notifier::isConnectivityCheckAvailableChanged, this, soon);
    connect(news, &NM::Notifier::isConnectivityCheckEnabledChanged, this, soon);
    connect(news, &NM::Notifier::deviceAdded, this, [this] { watchDevices(); });
    connect(news, &NM::Notifier::deviceRemoved, this, [this, soon] {
        if (!wifi())
            stopJoining();
        soon();
    });
    connect(news, &NM::Notifier::serviceAppeared, this, [this] { watchDevices(); });
    connect(news, &NM::Notifier::serviceDisappeared, this, soon);
    connect(NM::settingsNotifier(), &NM::SettingsNotifier::connectionAdded, this, soon);
    connect(NM::settingsNotifier(), &NM::SettingsNotifier::connectionRemoved, this, soon);
    watchDevices();
}

void Network::watchDevices()
{
    const auto soon = [this] { if (!m_soon.isActive()) m_soon.start(); };
    const auto devices = NM::networkInterfaces();
    for (const auto &device : devices) {
        disconnect(device.data(), nullptr, this, nullptr);
        connect(device.data(), &NM::Device::ipV4ConfigChanged, this, soon);
        const auto radio = device.objectCast<NM::WirelessDevice>();
        if (device->type() != NM::Device::Wifi || !radio)
            continue;
        connect(radio.data(), &NM::WirelessDevice::networkAppeared, this, soon);
        connect(radio.data(), &NM::WirelessDevice::networkDisappeared, this, soon);
        connect(radio.data(), &NM::Device::stateChanged, this, [this, soon](NM::Device::State now, NM::Device::State, NM::Device::StateChangeReason why) {
            if (!m_joining.isEmpty()) {
                if (now == NM::Device::Activated) {
                    m_isNew = false;
                    stopJoining();
                } else if (now == NM::Device::Unavailable || now == NM::Device::Unmanaged) {
                    stopJoining(); // Wi-Fi was turned off.
                } else if (now == NM::Device::Failed) {
                    const bool password = why == NM::Device::NoSecretsReason || why == NM::Device::AuthSupplicantDisconnectReason
                        || why == NM::Device::AuthSupplicantFailedReason || why == NM::Device::AuthSupplicantTimeoutReason;
                    failed(password ? tr("That password did not work.") : tr("The network did not answer."), password);
                }
            }
            soon();
        });
    }
    soon();
}

/// Gives up on what is being joined, without a word.
void Network::stopJoining()
{
    m_patience.stop();
    const QString name = std::exchange(m_joining, QString());
    // What was never joined is not kept, or a wrong password would be tried again and again.
    if (std::exchange(m_isNew, false))
        forget(name);
    Q_EMIT changed();
}

void Network::failed(const QString &why, bool wrongPassword)
{
    const QString name = m_joining;
    stopJoining();
    Q_EMIT couldNotJoin(name, why, wrongPassword);
}

void Network::read()
{
    const auto radio = wifi();
    const auto active = NM::primaryConnection();
    m_hasWifi = !radio.isNull();
    m_canAsk = NM::isConnectivityCheckAvailable();
    m_asks = NM::isConnectivityCheckEnabled();
    m_kind = u"none"_s;
    m_name.clear();
    m_address.clear();
    if (active) {
        m_kind = active->type() == NM::ConnectionSettings::Wireless ? u"wifi"_s : u"cable"_s;
        m_name = active->id();
        if (const auto addresses = active->ipV4Config().addresses(); !addresses.isEmpty())
            m_address = addresses.first().ip().toString();
    }
    m_strength = 0;
    m_networks.clear();
    if (radio && NM::isWirelessEnabled()) {
        const auto used = radio->activeAccessPoint();
        if (used)
            m_strength = used->signalStrength();
        if (used && m_kind == "wifi"_L1)
            m_name = used->ssid();
        auto all = radio->networks();
        // The one in use first, then the stronger. In four steps and then by name, or the list
        // would move under the person's thumb with every change in the air.
        const auto place = [&used](const auto &one) {
            return std::pair(used && used->ssid() == one->ssid() ? -4 : -one->signalStrength() / 26, one->ssid());
        };
        std::sort(all.begin(), all.end(), [&place](const auto &a, const auto &b) { return place(a) < place(b); });
        for (const auto &network : std::as_const(all)) {
            const auto point = network->referenceAccessPoint();
            if (network->ssid().isEmpty() || !point)
                continue;
            const auto how = joinBy(point);
            m_networks << QVariantMap{
                {u"name"_s, network->ssid()},
                {u"strength"_s, network->signalStrength()},
                {u"locked"_s, how == decide::Join::Password || how == decide::Join::NewPassword},
                {u"cannot"_s, how == decide::Join::Cannot},
                {u"known"_s, bool(knownAs(network->ssid()))},
                {u"used"_s, used && used->ssid() == network->ssid() && radio->state() == NM::Device::Activated},
            };
        }
    }
    Q_EMIT changed();
}

bool Network::wifiOn() const { return NM::isWirelessEnabled(); }
void Network::setWifiOn(bool on) { NM::setWirelessEnabled(on); }

void Network::setAsks(bool on)
{
    // KDE's library can read this, but not change it. NetworkManager keeps it over a restart.
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.NetworkManager"_s, u"/org/freedesktop/NetworkManager"_s, u"org.freedesktop.DBus.Properties"_s, u"Set"_s);
    call << u"org.freedesktop.NetworkManager"_s << u"ConnectivityCheckEnabled"_s << QVariant::fromValue(QDBusVariant(on));
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        if (watcher->isError())
            qWarning() << "The question for the internet could not be changed:" << watcher->error().message();
        read();
    });
}

void Network::look()
{
    if (const auto radio = wifi())
        radio->requestScan();
}

void Network::join(const QString &name, const QString &password)
{
    const auto radio = wifi();
    const auto network = radio ? radio->findNetwork(name) : NM::WirelessNetwork::Ptr();
    if (!network || !m_joining.isEmpty())
        return;
    m_joining = name;
    m_patience.start();
    const auto point = network->referenceAccessPoint();
    QDBusPendingCall call = QDBusPendingCall::fromCompletedCall({});
    if (const auto known = knownAs(name); known && password.isEmpty()) {
        m_isNew = false;
        call = NM::activateConnection(known->path(), radio->uni(), QString());
    } else {
        if (known)
            known->remove();
        m_isNew = true;
        NM::ConnectionSettings settings(NM::ConnectionSettings::Wireless);
        settings.setId(name);
        settings.setUuid(NM::ConnectionSettings::createNewUuid());
        settings.setAutoconnect(true);
        // Kept for this person. One for every user would need an administrator's password.
        settings.addToPermissions(qEnvironmentVariable("USER"), QString());
        const auto wireless = settings.setting(NM::Setting::Wireless).dynamicCast<NM::WirelessSetting>();
        wireless->setSsid(name.toUtf8());
        wireless->setInitialized(true);
        if (const auto how = joinBy(point); how != decide::Join::Open) {
            wireless->setSecurity(u"802-11-wireless-security"_s);
            const auto security = settings.setting(NM::Setting::WirelessSecurity).dynamicCast<NM::WirelessSecuritySetting>();
            security->setKeyMgmt(how == decide::Join::Encrypted ? NM::WirelessSecuritySetting::OWE
                                 : how == decide::Join::NewPassword ? NM::WirelessSecuritySetting::SAE : NM::WirelessSecuritySetting::WpaPsk);
            if (!password.isEmpty())
                security->setPsk(password);
            security->setInitialized(true);
        }
        call = NM::addAndActivateConnection(settings.toMap(), radio->uni(), point->uni());
    }
    Q_EMIT changed();
    auto *watcher = new QDBusPendingCallWatcher(call, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        if (watcher->isError())
            failed(watcher->error().message(), false);
    });
}

void Network::forget(const QString &name)
{
    if (const auto known = knownAs(name))
        known->remove();
    if (name == m_joining)
        stopJoining();
}
