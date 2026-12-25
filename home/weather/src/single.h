// One window is enough. Who starts the app a second time gets the first one.
#pragma once
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QObject>
#include <QVariantMap>

class Single : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Application")
public:
    /// True if one runs already and comes to the front.
    bool handOver(bool ringing)
    {
        auto bus = QDBusConnection::sessionBus();
        bus.registerObject(path, this, QDBusConnection::ExportScriptableSlots);
        if (!bus.interface() || bus.interface()->registerService(name) == QDBusConnectionInterface::ServiceRegistered)
            return false;
        auto call = QDBusMessage::createMethodCall(name, path, QStringLiteral("org.freedesktop.Application"), QStringLiteral("Activate"));
        // With this the window manager knows that a person wants it in front.
        call << QVariantMap{{QStringLiteral("activation-token"), qEnvironmentVariable("XDG_ACTIVATION_TOKEN")}, {QStringLiteral("ringing"), ringing}};
        return bus.call(call, QDBus::Block, 5000).type() == QDBusMessage::ReplyMessage;
    }
Q_SIGNALS:
    void asked();
    /// Something rings, and nobody else shows it.
    void rings();
public Q_SLOTS:
    Q_SCRIPTABLE void Activate(const QVariantMap &how)
    {
        if (const QByteArray token = how.value(QStringLiteral("activation-token")).toString().toUtf8(); !token.isEmpty())
            qputenv("XDG_ACTIVATION_TOKEN", token);
        if (how.value(QStringLiteral("ringing")).toBool())
            Q_EMIT rings();
        Q_EMIT asked();
    }

private:
    const QString name = QStringLiteral("io.github.oncrumpet.weather"), path = QStringLiteral("/io/github/oncrumpet/weather");
};
