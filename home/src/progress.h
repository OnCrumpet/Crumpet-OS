#pragma once

#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QHash>
#include <QObject>
#include <QVariantMap>

/// How far apps are with a download, for their tiles. They say it with the signal that Plasma's panel and
/// others show too, com.canonical.Unity.LauncherEntry.
class Progress : public QObject
{
    Q_OBJECT
    /// Percent by the app's id, only for those that have something under way.
    Q_PROPERTY(QVariantMap of READ of NOTIFY changed)

public:
    explicit Progress(QObject *parent = nullptr);
    QVariantMap of() const { return m_of; }

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void update(const QString &app, const QVariantMap &says, const QDBusMessage &message);

private:
    struct Said {
        QString who; // one that ends in the middle says no more
        QVariantMap what;
    };
    QVariantMap m_of;
    QHash<QString, Said> m_said; // by app
    QDBusServiceWatcher m_watcher;
};
