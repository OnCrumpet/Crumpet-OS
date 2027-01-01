// The sleep timer: after the minutes that were chosen the TV is turned off. It only counts, and says when
// the last minute begins and when it is over. main.cpp then lets the device sleep.
#pragma once
#include <QObject>
#include <QString>
#include <QTimer>
#include <functional>

class Bedtime : public QObject
{
    Q_OBJECT
    /// What was chosen, or 0 when it is off.
    Q_PROPERTY(int chosen READ chosen NOTIFY changed)
    /// How many are left, a begun one counted whole.
    Q_PROPERTY(int left READ left NOTIFY changed)
    /// The last minute: whoever is still there is asked.
    Q_PROPERTY(bool soon READ soon NOTIFY changed)
    /// Something rings. Nobody turned that off yet, so the TV stays on for it, and seven minutes longer.
    Q_PROPERTY(bool waits MEMBER m_waits WRITE setWaits NOTIFY changed)
public:
    /// `file` keeps it while this program is started again, and is gone after a restart of the device. `now` is
    /// a clock in milliseconds that stands still while the device sleeps.
    explicit Bedtime(const QString &file, std::function<qint64()> now = monotonic, QObject *parent = nullptr);
    int chosen() const { return m_chosen; }
    int left() const;
    bool soon() const { return m_chosen && m_end - m_now() <= 60000; }
    /// From now on, or never with 0.
    Q_INVOKABLE void set(int minutes);
    void setWaits(bool waits);
    void look();
    static qint64 monotonic();
Q_SIGNALS:
    void changed();
    void over();

private:
    void keep();
    const QString m_file;
    const std::function<qint64()> m_now;
    QTimer m_ticks;
    qint64 m_end = 0;
    int m_chosen = 0, m_said = 0;
    bool m_waits = false, m_saidSoon = false;
};
