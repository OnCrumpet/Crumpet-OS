// "Softer loud sounds", for a film at night. A PipeWire program of its own does it (night/), and runs only
// while this is on. This one starts and ends it.
#pragma once
#include <QObject>
#include <QSettings>

class QDBusMessage;

class Night : public QObject
{
    Q_OBJECT
    /// The part that does it is on this device.
    Q_PROPERTY(bool able MEMBER m_able CONSTANT)
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed)
public:
    explicit Night(const QString &part, QObject *parent = nullptr);
    bool on() const { return m_able && m_settings.value("night", false).toBool(); }
    void setOn(bool on);
    /// The sound server's names for its two ends: an output that nobody should choose, and something that
    /// plays all the time without being an app.
    static bool isPart(const QString &name) { return name == QLatin1String("crumpet-night") || name == QLatin1String("crumpet-night-out"); }
    /// The sound server was away. The service ends with it, and systemd does not start it again.
    void soundIsBack() { if (on()) tell(true); }
Q_SIGNALS:
    void changed();
    /// It was switched on, and does not run. It is off again.
    void couldNot();

private:
    void tell(bool start);
    void check();
    const bool m_able;
    QSettings m_settings;
    int m_turn = 0;
};
