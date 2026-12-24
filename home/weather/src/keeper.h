// Keeps the timers and the alarms, and rings. It runs without the app, and has no window: the home
// screen shows what rings, or the app does where there is another home screen. Also tells the home
// screen the weather, if the person wants it there.
#pragma once
#include "bells.h"
#include "chime.h"
#include "choices.h"
#include "source.h"
#include <QJsonArray>
#include <QObject>
#include <QTimer>
#include <optional>

class Keeper : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.oncrumpet.clock")
public:
    explicit Keeper(QObject *parent = nullptr);
    bool serve();

public Q_SLOTS:
    /// Everything there is, as JSON: { alarms, timers, ringing, missed, unsaved }.
    /// "unsaved" if the disk is full: they ring only as long as the device stays on.
    Q_SCRIPTABLE QString State() const;
    /// Starts a timer.
    Q_SCRIPTABLE void Time(int seconds);
    /// Adds an alarm, or changes the one with the same id.
    Q_SCRIPTABLE void Wake(const QString &alarm);
    Q_SCRIPTABLE void Remove(int id);
    /// Ends the ringing, for good or for five minutes.
    Q_SCRIPTABLE void Stop();
    Q_SCRIPTABLE void Later();
    /// Somebody shows what rings, so the app need not open.
    Q_SCRIPTABLE void Shown() { m_open.stop(); }
    /// What was missed was said.
    Q_SCRIPTABLE void Told();
    /// The weather for the home screen as JSON, { sign, warm, says, place }, or "" while it is not
    /// wanted or not known. Asks for a new one if this one is old.
    Q_SCRIPTABLE QString Glance();
Q_SIGNALS:
    Q_SCRIPTABLE void Changed(const QString &state);
    Q_SCRIPTABLE void GlanceChanged(const QString &glance);

private:
    struct Rings { QString kind; int id, seconds, minutes; QDateTime at; };
    static QJsonObject missedOf(const Rings &one);
    void read();
    void save();
    void look();
    void ring(const Rings &what);
    void quiet();
    void tell();
    int fresh() { return ++m_last; }
    static bells::Moment now();
    /// The app may have removed a place while its answer was on its way.
    void forgetRemoved();
    QString glance();
    QList<bells::Alarm> m_alarms;
    QList<bells::Timer> m_timers;
    QList<Rings> m_ringing;
    QJsonArray m_missed;
    int m_last = 0;
    bool m_unsaved = false, m_starting = true;
    std::optional<qint64> m_apart; ///< between the clock on the wall and the one nobody can set
    QTimer m_next, m_open, m_enough;
    Chime m_chime;
    Choices m_choices;
    Source m_source;
    QList<Spot> m_asked; ///< places asked for
    QString m_glance;
};
