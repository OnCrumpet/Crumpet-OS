// The power button, the lock, and the screen going dark.
#pragma once
#include "../../home/src/decide.h"
#include <QDBusUnixFileDescriptor>
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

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
    void say(decide::HomeButton::Said said);
    void screenOff();
    bool m_locked = false, m_locking = false;
    decide::HomeButton m_button;
    QElapsedTimer m_clock;
    QTimer m_still;
    QDBusUnixFileDescriptor m_mine;
};
