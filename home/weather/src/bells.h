// Timers and alarms: when each one is due. Without a clock of its own, so that it can be tested.
#pragma once
#include <QDateTime>
#include <QJsonObject>
#include <QList>

namespace bells {

struct Alarm {
    int id = 0;
    int minutes = 7 * 60; ///< after midnight, by the clock on the wall
    QList<int> days;      ///< 1 is Monday. Empty: once
    bool on = true;
    /// When it is due next, or nothing while it is off. Kept, or one that came while the device was
    /// off would never be missed.
    QDateTime next;
};

struct Timer {
    int id = 0;
    int seconds = 0;      ///< how long it was set for
    QDateTime ends;
    /// The same by a clock that nobody can set, for as long as the device runs: milliseconds since
    /// it started, and which start that was.
    qint64 endsUp = 0;
    QString start;
};

/// What the clocks say.
struct Moment {
    QDateTime wall;
    qint64 up = 0;
    QString start;
};

/// The first time after `after` that this alarm is due. In spring, one in the hour that is left out
/// comes as soon as that hour is over.
QDateTime nextOf(const Alarm &alarm, const QDateTime &after);
/// In milliseconds, below 0 when it is over.
qint64 leftOf(const Timer &timer, const Moment &now);

/// What there is to do at a moment, once what is over was taken out of the lists.
struct Due {
    QList<Timer> timers; ///< ring now
    QList<Alarm> alarms;
    QList<Timer> missedTimers;
    QList<Alarm> missedAlarms;
    qint64 wait = 20000; ///< milliseconds until to look again
    bool news = false;   ///< something changed
};
/// `clockSet`: the clock on the wall was set since the last look. An alarm that it jumped over by
/// far was not slept through: it is due when its hour comes by the right clock.
Due due(QList<Alarm> &alarms, QList<Timer> &timers, const Moment &now, bool clockSet);

/// How late something may still ring. After that nobody waits for it, and it is only told.
constexpr int late = 15 * 60;

QJsonObject toJson(const Alarm &alarm);
QJsonObject toJson(const Timer &timer);
/// Nothing if it makes no sense, as in a file that was cut short.
bool fromJson(const QJsonObject &from, Alarm &alarm);
bool fromJson(const QJsonObject &from, Timer &timer);

}
