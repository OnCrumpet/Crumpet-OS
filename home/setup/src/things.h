// What the person has plugged in or built in, so that the setup asks only what matters for it.
// It is read from the kernel's own list on this device, and is neither kept nor sent anywhere.
#pragma once
#include <QObject>
#include <QTimer>
#include <QVariantList>

namespace things
{
struct Thing {
    QString kind, name; // "keyboard", "mouse", "controller" or "touch"
    bool wireless = false; // over Bluetooth
    QString place; // of a controller: two of the same kind differ only in this
    bool operator==(const Thing &) const = default;
};
/// From the text of /proc/bus/input/devices. Buttons, lids and remotes are not in it.
QList<Thing> in(const QString &list);
/// Whether the TV's own remote may be heard, over the HDMI cable (CEC).
bool hasTvRemote(const QString &list);
}

class Things : public QObject
{
    Q_OBJECT
    /// kind and name of each that is not connected by Bluetooth, which has a list of its own.
    Q_PROPERTY(QVariantList plugged MEMBER m_plugged NOTIFY changed)
    /// Many small remotes with a USB stick say that they are one too. Asking then does no harm.
    Q_PROPERTY(bool keyboard MEMBER m_keyboard NOTIFY changed)
    /// This device can hear the TV's own remote. Whether that TV sends anything is not known.
    Q_PROPERTY(bool tvRemote MEMBER m_tvRemote NOTIFY changed)
public:
    explicit Things(QObject *parent = nullptr);
Q_SIGNALS:
    void changed();

private:
    void look();
    QTimer m_again;
    QList<things::Thing> m_found;
    QVariantList m_plugged;
    bool m_keyboard = false, m_tvRemote = false;
};
