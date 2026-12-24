// The timers and alarms as a screen sees them: crumpet-clock keeps them, and this one asks it. The
// app and the home screen both use it.
#pragma once
#include <QDBusMessage>
#include <QObject>
#include <QTime>
#include <QVariantList>
#include <QVariantMap>

class Clock : public QObject
{
    Q_OBJECT
    /// { id, minutes, days, on, next }
    Q_PROPERTY(QVariantList alarms MEMBER m_alarms NOTIFY changed)
    /// { id, seconds, ends }: `ends` as JavaScript counts, in milliseconds since 1970.
    Q_PROPERTY(QVariantList timers MEMBER m_timers NOTIFY changed)
    /// { id, kind, seconds, minutes }: "kind" is "timer" or "alarm".
    Q_PROPERTY(QVariantList ringing MEMBER m_ringing NOTIFY changed)
    /// What did not ring as the device was off: the same, and `rang` if it did and nobody came.
    Q_PROPERTY(QVariantList missed MEMBER m_missed NOTIFY changed)
    /// The disk is full: they ring only as long as the device stays on.
    Q_PROPERTY(bool unsaved MEMBER m_unsaved NOTIFY changed)
    /// { sign, warm, says, place } for the home screen, or empty.
    Q_PROPERTY(QVariantMap glance MEMBER m_glance NOTIFY glanceChanged)
public:
    /// The home screen only listens: without timers and alarms nothing has to run.
    explicit Clock(bool starts, QObject *parent = nullptr);
    Q_INVOKABLE void time(int seconds) { tell(QStringLiteral("Time"), {seconds}); }
    Q_INVOKABLE void wake(const QVariantMap &alarm);
    Q_INVOKABLE void remove(int id) { tell(QStringLiteral("Remove"), {id}); }
    Q_INVOKABLE void stop() { tell(QStringLiteral("Stop")); }
    Q_INVOKABLE void later() { tell(QStringLiteral("Later")); }
    Q_INVOKABLE void shown() { tell(QStringLiteral("Shown")); }
    Q_INVOKABLE void told() { tell(QStringLiteral("Told")); }
    /// Call it now and then while somebody can see the weather.
    Q_INVOKABLE void lookOut();
    /// As the country writes the time, unless the person wants the other clock. In minutes after midnight.
    Q_INVOKABLE static QString written(int minutes) { return written(QTime(0, 0).addSecs(minutes * 60)); }
    /// `brief`: "9 AM", where the country or the person counts to twelve.
    static QString written(const QTime &time, bool brief = false);
Q_SIGNALS:
    void changed();
    void glanceChanged();
    /// The program that keeps them does not answer.
    void couldNot();

private Q_SLOTS:
    void hear(const QString &state);
    void see(const QString &glance);

private:
    void ask();
    void tell(const QString &method, const QVariantList &what = {});
    static QDBusMessage call(const QString &method);
    const bool m_starts;
    QVariantList m_alarms, m_timers, m_ringing, m_missed;
    bool m_unsaved = false;
    QVariantMap m_glance;
};
