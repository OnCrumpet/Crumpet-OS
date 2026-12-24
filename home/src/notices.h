// What apps have to say, as org.freedesktop.Notifications: shown for a moment, then gone.
#pragma once
#include <QDBusContext>
#include <QObject>
#include <QVariantMap>

class Notices : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
public:
    explicit Notices(QObject *parent = nullptr);
public Q_SLOTS:
    Q_SCRIPTABLE uint Notify(const QString &app, uint replaces, const QString &icon, const QString &title, const QString &text, const QStringList &actions, const QVariantMap &hints, int timeout);
    Q_SCRIPTABLE void CloseNotification(uint id);
    Q_SCRIPTABLE QStringList GetCapabilities() const { return {QStringLiteral("body")}; }
    Q_SCRIPTABLE QString GetServerInformation(QString &vendor, QString &version, QString &spec) const;
    void gone(uint id, bool closed);
Q_SIGNALS:
    Q_SCRIPTABLE void NotificationClosed(uint id, uint reason);
    void shown(uint id, const QString &icon, const QString &title, const QString &text, bool urgent);
    void withdrawn(uint id);

private:
    uint m_last = 0;
};
