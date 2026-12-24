// The batteries of controllers and other things that are connected, as the kernel knows them.
// What tells Bluetooth itself is in bluetooth.h.
#pragma once
#include <QObject>
#include <QTimer>
#include <QVariantList>

class Batteries : public QObject
{
    Q_OBJECT
    /// { id, name (often empty for a controller), sign, percent, about (true when it only knows a word for it), charging }
    Q_PROPERTY(QVariantList list MEMBER m_list NOTIFY changed)
public:
    explicit Batteries(QObject *parent = nullptr);
    /// The kernel does not tell when one changes, so whoever shows them asks first.
    Q_INVOKABLE void look();
Q_SIGNALS:
    void changed();

private:
    QVariantList m_list;
    QTimer m_again;
};
