// The way in for Crumpet Help (help/): it asks what there is to lead to, and to be led there. Over
// D-Bus, as io.github.oncrumpet.home.
//   State() -> a{sv}   grown: a grown-up has the device. pages: those of the settings, by the names
//                      in SettingsPage.qml, and apps: those on the home screen, by their ids. None
//                      of either for a child. now: what may be the trouble, "offline" or "silent"
//   Open(s) -> b       one of these pages or apps. Refused unless a grown-up is there, and while a
//                      PIN is typed, as the rest of it would go to whatever came up
// Any program of the person can ask. So it leads only to what the home screen shows them anyway.
#pragma once
#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <functional>

class Door : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.oncrumpet.home")
    /// What the interface has, which people may have changed.
    Q_PROPERTY(QStringList pages MEMBER m_pages NOTIFY changed)
    Q_PROPERTY(QStringList apps MEMBER m_apps NOTIFY changed)
    Q_PROPERTY(bool busy MEMBER m_busy NOTIFY changed)
    Q_PROPERTY(QStringList now MEMBER m_now NOTIFY changed)
public:
    /// `grown` says whether a grown-up has the device: not a child, and not nobody yet.
    explicit Door(std::function<bool()> grown, QObject *parent = nullptr);
    void open();
Q_SIGNALS:
    void changed();
    void asked(const QString &what);
public Q_SLOTS:
    Q_SCRIPTABLE QVariantMap State() const;
    Q_SCRIPTABLE bool Open(const QString &what);

private:
    const std::function<bool()> m_grown;
    QStringList m_pages, m_apps, m_now;
    bool m_busy = false;
};
