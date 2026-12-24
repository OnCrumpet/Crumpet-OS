// The power button, the lock, and the screen going dark.
#pragma once
#include <QDBusUnixFileDescriptor>
#include <QDeadlineTimer>
#include <QObject>
#include <QTimer>

class Power : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.Solid.PowerManagement")
    Q_PROPERTY(bool locked MEMBER m_locked NOTIFY changed)
public:
    explicit Power(QObject *parent = nullptr);
    /// Locks, and then turns the screen off if asked.
    Q_INVOKABLE void lock(bool dark = false);
    /// Back to Plasma Mobile, from now on.
    Q_INVOKABLE void usePlasma();
public Q_SLOTS:
    /// Turns the screen on. KDE's telephone asks for it when a call comes in. In Plasma its power
    /// service answers, which does not run here.
    Q_SCRIPTABLE void wakeup();
Q_SIGNALS:
    void changed();
    /// The button was held: turn off, restart and so on.
    void menu();
    void couldNot(const QString &why);
private Q_SLOTS:
    void setLocked(bool locked);
private:
    void screen(bool on);
    void rest();
    bool m_locked = false, m_locking = false, m_unused = false;
    QTimer m_dark;
    QDeadlineTimer m_rings;
    QDBusUnixFileDescriptor m_mine;
};
