// The power button, the lock, and the screen going dark.
#pragma once
#include <QDBusUnixFileDescriptor>
#include <QObject>

class Power : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool locked MEMBER m_locked NOTIFY changed)
public:
    explicit Power(QObject *parent = nullptr);
    /// Locks, and then turns the screen off if asked.
    Q_INVOKABLE void lock(bool dark = false);
    /// Back to Plasma Mobile, from now on.
    Q_INVOKABLE void usePlasma();
Q_SIGNALS:
    void changed();
    /// The button was held: turn off, restart and so on.
    void menu();
    void couldNot(const QString &why);
private Q_SLOTS:
    void setLocked(bool locked);
private:
    void screenOff();
    bool m_locked = false, m_locking = false;
    QDBusUnixFileDescriptor m_mine;
};
