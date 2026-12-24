// The network: how this device is connected, and joining a Wi-Fi network.
#pragma once
#include <QObject>
#include <QTimer>
#include <QVariantList>

class Network : public QObject
{
    Q_OBJECT
    /// "cable", "wifi" or "none".
    Q_PROPERTY(QString kind MEMBER m_kind NOTIFY changed)
    Q_PROPERTY(QString name MEMBER m_name NOTIFY changed)
    Q_PROPERTY(QString address MEMBER m_address NOTIFY changed)
    Q_PROPERTY(int strength MEMBER m_strength NOTIFY changed)
    Q_PROPERTY(bool hasWifi MEMBER m_hasWifi NOTIFY changed)
    Q_PROPERTY(bool wifiOn READ wifiOn WRITE setWifiOn NOTIFY changed)
    /// The one in use, then the strongest: name, strength, locked (it has a password), cannot
    /// (it needs more than that), known, used.
    Q_PROPERTY(QVariantList networks MEMBER m_networks NOTIFY changed)
    /// The network being joined, or an empty text.
    Q_PROPERTY(QString joining MEMBER m_joining NOTIFY changed)
    /// Whether NetworkManager asks a server now and then if there is internet, and can be told not to.
    Q_PROPERTY(bool canAsk MEMBER m_canAsk NOTIFY changed)
    Q_PROPERTY(bool asks MEMBER m_asks WRITE setAsks NOTIFY changed)
public:
    explicit Network(QObject *parent = nullptr);
    bool wifiOn() const;
    void setWifiOn(bool on);
    void setAsks(bool on);
    Q_INVOKABLE void look();
    /// The password is empty for an open network and for one that is known.
    Q_INVOKABLE void join(const QString &name, const QString &password);
    Q_INVOKABLE void forget(const QString &name);
Q_SIGNALS:
    void changed();
    void couldNotJoin(const QString &name, const QString &why, bool wrongPassword);

private:
    void read();
    void watchDevices();
    void stopJoining();
    void failed(const QString &why, bool wrongPassword);
    QString m_kind = QStringLiteral("none"), m_name, m_address, m_joining;
    int m_strength = 0;
    bool m_hasWifi = false, m_canAsk = false, m_asks = false, m_isNew = false;
    QVariantList m_networks;
    QTimer m_soon, m_patience;
};
