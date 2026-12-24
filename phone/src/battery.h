// The battery, as UPower sees it.
#pragma once
#include <QObject>
#include <QVariantMap>

class Battery : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool works MEMBER m_works NOTIFY changed)
    Q_PROPERTY(int percent MEMBER m_percent NOTIFY changed)
    Q_PROPERTY(bool charging MEMBER m_charging NOTIFY changed)
    /// Until it is empty, or full while it charges. 0 when nobody knows.
    Q_PROPERTY(int minutes MEMBER m_minutes NOTIFY changed)
public:
    explicit Battery(QObject *parent = nullptr);
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void read();
private:
    bool m_works = false, m_charging = false;
    int m_percent = 0, m_minutes = 0;
};
