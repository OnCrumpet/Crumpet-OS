#include "drives.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QEventLoop>
#include <QLocale>
#include <algorithm>

using namespace Qt::StringLiterals;
using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;
using Paths = QList<QByteArray>;
Q_DECLARE_METATYPE(Interfaces)
Q_DECLARE_METATYPE(Objects)
Q_DECLARE_METATYPE(Paths)

static const QString service = u"org.freedesktop.UDisks2"_s, top = u"/org/freedesktop/UDisks2"_s;
static const QString filesystem = service + u".Filesystem"_s, block = service + u".Block"_s, drive = service + u".Drive"_s;

Drives::Drives(QObject *parent) : QObject(parent)
{
    qDBusRegisterMetaType<Interfaces>();
    qDBusRegisterMetaType<Objects>();
    qDBusRegisterMetaType<Paths>();
    // One stick brings a dozen of these within a moment.
    m_soon.setSingleShot(true);
    m_soon.setInterval(250);
    connect(&m_soon, &QTimer::timeout, this, &Drives::look);
    auto bus = QDBusConnection::systemBus();
    const QString manager = u"org.freedesktop.DBus.ObjectManager"_s;
    bus.connect(service, top, manager, u"InterfacesAdded"_s, this, SLOT(soon()));
    bus.connect(service, top, manager, u"InterfacesRemoved"_s, this, SLOT(soon()));
    bus.connect(service, {}, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s, {filesystem}, {}, this, SLOT(soon()));
    look();
}

Drives::~Drives()
{
    // Whoever listens is on the way out too.
    disconnect(this, &Drives::changed, nullptr, nullptr);
    disconnect(this, &Drives::cannotOpen, nullptr, nullptr);
    // One that is being opened would stay open otherwise, for reading only. udisks takes a moment.
    if (m_opening) {
        QEventLoop wait;
        connect(this, &Drives::opened, &wait, [&] { if (!m_opening) wait.quit(); });
        QTimer::singleShot(10000, &wait, &QEventLoop::quit);
        wait.exec();
        if (m_opening)
            qWarning() << "A stick that is slow to open stays open.";
    }
    // For the next program, which may want to write to it.
    for (auto it = m_asked.cbegin(); it != m_asked.cend(); ++it)
        if (it.value()) {
            auto call = QDBusMessage::createMethodCall(service, it.key(), filesystem, u"Unmount"_s);
            call << QVariantMap{{u"auth.no_user_interaction"_s, true}};
            if (const auto reply = QDBusConnection::systemBus().call(call, QDBus::Block, 2000); reply.type() == QDBusMessage::ErrorMessage)
                qWarning() << "A stick stays open:" << reply.errorMessage();
        }
}

void Drives::look()
{
    const auto call = QDBusMessage::createMethodCall(service, top, u"org.freedesktop.DBus.ObjectManager"_s, u"GetManagedObjects"_s);
    auto *wait = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(wait, &QDBusPendingCallWatcher::finished, this, [this, wait] {
        wait->deleteLater();
        const QDBusPendingReply<Objects> reply = *wait;
        if (reply.isError()) {
            qWarning() << "Cannot see what is plugged in:" << reply.error().message();
            return;
        }
        const Objects objects = reply.value();
        const auto placesOf = [](const Interfaces &object) {
            QStringList places;
            for (const QByteArray &place : qdbus_cast<Paths>(object[filesystem].value(u"MountPoints"_s)))
                places << QString::fromLocal8Bit(place.constData()); // Ends with a zero byte.
            return places;
        };
        const auto driveOf = [](const Interfaces &object) { return object[block].value(u"Drive"_s).value<QDBusObjectPath>(); };
        // The stick the system itself runs from holds nothing of the person's.
        QList<QDBusObjectPath> systems;
        for (const Interfaces &object : objects)
            for (const QString &place : placesOf(object))
                if (!place.startsWith("/run/media/"_L1) && !place.startsWith("/media/"_L1) && !place.startsWith("/mnt/"_L1))
                    systems << driveOf(object);
        QList<Drive> now;
        QStringList present;
        for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
            const QVariantMap about = it.value()[block], on = objects.value(driveOf(it.value()))[drive];
            const QString bus = on.value(u"ConnectionBus"_s).toString();
            if (!it.value().contains(filesystem) || about.value(u"HintIgnore"_s).toBool()
                || about.value(u"Size"_s).toULongLong() == 0 /* A card reader without a card. */ || systems.contains(driveOf(it.value()))
                || !(on.value(u"Removable"_s).toBool() || bus == "usb"_L1 || bus == "sdio"_L1))
                continue;
            const QString id = it.key().path();
            present << id;
            QString name = about.value(u"IdLabel"_s).toString();
            if (name.isEmpty())
                name = tr("USB stick, %1").arg(QLocale().formattedDataSize(about.value(u"Size"_s).toLongLong(), 0, QLocale::DataSizeSIFormat));
            if (const QStringList places = placesOf(it.value()); !places.isEmpty())
                now << Drive{id, name, places.first()};
            else if (!m_asked.contains(id))
                open(id, name);
        }
        m_asked.removeIf([&](const auto &one) { return !present.contains(one.key()); });
        std::sort(now.begin(), now.end(), [](const Drive &a, const Drive &b) { return a.id < b.id; });
        if (now != m_list) {
            m_list = now;
            Q_EMIT changed();
        }
    });
}

void Drives::open(const QString &id, const QString &name)
{
    m_asked[id] = false;
    ++m_opening;
    auto call = QDBusMessage::createMethodCall(service, id, filesystem, u"Mount"_s);
    call << QVariantMap{{u"options"_s, u"ro"_s}, {u"auth.no_user_interaction"_s, true}};
    auto *wait = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call, 60000), this);
    connect(wait, &QDBusPendingCallWatcher::finished, this, [this, wait, id, name] {
        wait->deleteLater();
        const QDBusPendingReply<QString> reply = *wait;
        if (!reply.isError()) {
            m_asked[id] = true;
            soon();
        } else if (reply.error().name().endsWith("AlreadyMounted"_L1)) {
            // Somebody else was faster, and may let go of it again: a Photos that is just closing does.
            m_asked.remove(id);
            soon();
        } else if (m_asked.contains(id)) { // Else it was pulled out meanwhile.
            Q_EMIT cannotOpen(name, reply.error().message());
        }
        --m_opening;
        Q_EMIT opened();
    });
}
