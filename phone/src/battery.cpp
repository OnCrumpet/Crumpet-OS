#include "battery.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

using namespace Qt::StringLiterals;

static const auto service = u"org.freedesktop.UPower"_s, path = u"/org/freedesktop/UPower/devices/DisplayDevice"_s;

Battery::Battery(QObject *parent)
    : QObject(parent)
{
    QDBusConnection::systemBus().connect(service, path, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s, this, SLOT(read()));
    read();
}

void Battery::read()
{
    auto ask = QDBusMessage::createMethodCall(service, path, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    ask << u"org.freedesktop.UPower.Device"_s;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(ask), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *watcher;
        const QVariantMap is = reply.isError() ? QVariantMap() : reply.value();
        const uint state = is[u"State"_s].toUInt();
        m_works = is[u"IsPresent"_s].toBool() && is[u"Type"_s].toUInt() == 2;
        m_percent = qRound(is[u"Percentage"_s].toDouble());
        m_charging = state == 1 || state == 4 || state == 5; // Charging, full, or about to.
        m_minutes = int(is[m_charging ? u"TimeToFull"_s : u"TimeToEmpty"_s].toLongLong() / 60);
        Q_EMIT changed();
    });
}
