// Makes sure that the app runs once, and lets others ask it to show something: "crumpet-photos FILE"
// or org.freedesktop.Application on the session bus
// (https://specifications.freedesktop.org/desktop-entry-spec/latest/dbus.html).
#pragma once
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QObject>
#include <QUrl>
#include <QVariantMap>

class Single : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Application")
public:
    /// APP is the last part of its name: "photos".
    explicit Single(const QString &app) : name(QStringLiteral("io.github.oncrumpet.") + app), path(QStringLiteral("/io/github/oncrumpet/") + app) {}
    /// True if one runs already and has taken over.
    bool handOver(const QUrl &file)
    {
        auto bus = QDBusConnection::sessionBus();
        bus.registerObject(path, this, QDBusConnection::ExportScriptableSlots);
        if (bus.interface() && bus.interface()->registerService(name) == QDBusConnectionInterface::ServiceRegistered)
            return false;
        auto call = QDBusMessage::createMethodCall(name, path, QStringLiteral("org.freedesktop.Application"), file.isEmpty() ? QStringLiteral("Activate") : QStringLiteral("Open"));
        if (!file.isEmpty())
            call << QStringList(file.toString(QUrl::FullyEncoded));
        // With this the window manager knows that a person wants it in front.
        call << QVariantMap{{QStringLiteral("activation-token"), qEnvironmentVariable("XDG_ACTIVATION_TOKEN")}};
        return bus.call(call, QDBus::Block, 5000).type() == QDBusMessage::ReplyMessage;
    }
    /// Before it ends, which can take a moment: one that is started meanwhile runs by itself.
    void leave()
    {
        auto bus = QDBusConnection::sessionBus();
        bus.unregisterService(name);
        bus.unregisterObject(path);
    }
Q_SIGNALS:
    void asked(const QUrl &file);
public Q_SLOTS:
    Q_SCRIPTABLE void Activate(const QVariantMap &how) { Open({}, how); }
    Q_SCRIPTABLE void Open(const QStringList &files, const QVariantMap &how)
    {
        if (const QByteArray token = how.value(QStringLiteral("activation-token")).toString().toUtf8(); !token.isEmpty())
            qputenv("XDG_ACTIVATION_TOKEN", token);
        Q_EMIT asked(files.isEmpty() ? QUrl() : QUrl(files.first()));
    }
private:
    const QString name, path;
};
