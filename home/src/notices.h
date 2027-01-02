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
    /// With answers: whoever shows them can also pass on what the person pressed.
    explicit Notices(bool answers = false, QObject *parent = nullptr);
public Q_SLOTS:
    Q_SCRIPTABLE uint Notify(const QString &app, uint replaces, const QString &icon, const QString &title, const QString &text, const QStringList &actions, const QVariantMap &hints, int timeout);
    Q_SCRIPTABLE void CloseNotification(uint id);
    Q_SCRIPTABLE QStringList GetCapabilities() const { return m_answers ? QStringList{QStringLiteral("body"), QStringLiteral("actions"), QStringLiteral("persistence")} : QStringList{QStringLiteral("body")}; }
    Q_SCRIPTABLE QString GetServerInformation(QString &vendor, QString &version, QString &spec) const;
    void gone(uint id, bool closed);
    /// The person pressed one of the answers the app offered.
    void answer(uint id, const QString &key);
Q_SIGNALS:
    Q_SCRIPTABLE void NotificationClosed(uint id, uint reason);
    Q_SCRIPTABLE void ActionInvoked(uint id, const QString &key);
    /// `answers` has a key and then its words, for each. `entry` is the app's, if it said, and
    /// `rings` is true for a call that waits to be taken. `app` is its name for people, and `brief` is true for what
    /// nobody needs to read later.
    void shown(uint id, const QString &icon, const QString &title, const QString &text, bool urgent, const QStringList &answers, const QString &entry, bool rings, const QString &app, bool brief);
    void withdrawn(uint id);

private:
    const bool m_answers;
    uint m_last = 0;
};
