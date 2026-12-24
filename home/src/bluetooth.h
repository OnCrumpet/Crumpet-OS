// Bluetooth: finding remotes, controllers, headphones and keyboards, and pairing with them.
#pragma once
#include <BluezQt/Agent>
#include <BluezQt/Device>
#include <BluezQt/Manager>
#include <QObject>
#include <QTimer>
#include <QVariantList>

class Bluetooth : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool able MEMBER m_able NOTIFY changed)
    Q_PROPERTY(bool on MEMBER m_on NOTIFY changed)
    /// Those that belong to this device, then what is in the air: id, name, sign, paired, trusted,
    /// connected, battery (percent, or -1), useful (something for a TV),
    /// steers (it may be what the person holds right now).
    Q_PROPERTY(QVariantList devices MEMBER m_devices NOTIFY changed)
    /// The one that is being paired or connected, or an empty text.
    Q_PROPERTY(QString busy MEMBER m_busy NOTIFY changed)
public:
    explicit Bluetooth(QObject *parent = nullptr);
    ~Bluetooth() override;
    Q_INVOKABLE void turn(bool on);
    /// Only while someone looks at the list: it slows down what is connected.
    Q_INVOKABLE void look(bool looking);
    /// Pairs first where that is needed. One that nobody chose is not trusted yet, until `trust`.
    /// That alone stops nobody: small remotes come back by themselves all the same, until `forget`.
    Q_INVOKABLE void connectTo(const QString &id, bool trusted = true);
    Q_INVOKABLE void trust(const QString &id);
    Q_INVOKABLE void disconnectFrom(const QString &id);
    Q_INVOKABLE void forget(const QString &id);
    /// Stops what `busy` is about.
    Q_INVOKABLE void giveUp();
    /// To the last `asks`. An empty text says no.
    Q_INVOKABLE void answer(const QString &text);
Q_SIGNALS:
    void changed();
    /// While pairing. "same": does the device show this code? "type": type this code on the
    /// device, no answer is needed. "code": what code does the device show or have? An empty
    /// kind takes the question back.
    void asks(const QString &kind, const QString &name, const QString &code);
    void couldNotConnect(const QString &name, const QString &why);

private:
    class Agent;
    void read();
    void settle();
    void connectNow(const BluezQt::DevicePtr &device);
    void finish(const QString &why = {});
    BluezQt::DevicePtr find(const QString &id) const;
    BluezQt::Manager m_manager;
    Agent *m_agent;
    bool m_able = false, m_on = false, m_looking = false, m_pairing = false, m_trust = true;
    /// Connected, not trusted yet, and it may come back if it falls asleep meanwhile.
    QString m_proving;
    QVariantList m_devices;
    QString m_busy;
    QTimer m_soon, m_patience;
    std::function<void(const QString &)> m_answer;
};
