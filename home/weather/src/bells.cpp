#include "bells.h"
#include <QJsonArray>
#include <QTimeZone>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace bells {

QDateTime nextOf(const Alarm &alarm, const QDateTime &after)
{
    const QTime time = QTime(0, 0).addSecs(alarm.minutes * 60);
    for (int day = 0; day < 9; ++day) {
        const QDate date = after.date().addDays(day);
        if (!alarm.days.isEmpty() && !alarm.days.contains(date.dayOfWeek()))
            continue;
        // PreferLater: after the gap when the clock is put forward, and of an hour that comes
        // twice in autumn the first one, which is what an alarm is for.
        QDateTime at(date, time, after.timeZone(), QDateTime::TransitionResolution::LegacyBehavior);
        if (at > after)
            return at;
    }
    return {};
}

qint64 leftOf(const Timer &timer, const Moment &now)
{
    // After a restart only the clock on the wall is left.
    return timer.start == now.start ? timer.endsUp - now.up : now.wall.msecsTo(timer.ends);
}

Due due(QList<Alarm> &alarms, QList<Timer> &timers, const Moment &now, bool clockSet)
{
    Due is; // The clock may be set, or the device may sleep: so never wait for long.
    for (qsizetype i = 0; i < timers.size();) {
        const qint64 left = leftOf(timers[i], now);
        if (left > 0) {
            is.wait = qMin(is.wait, left);
            ++i;
            continue;
        }
        is.news = true;
        (left < -late * 1000 ? is.missedTimers : is.timers) << timers.takeAt(i);
    }
    for (Alarm &alarm : alarms) {
        if (!alarm.on)
            continue;
        const QDateTime next = nextOf(alarm, now.wall);
        const qint64 left = alarm.next.isValid() ? now.wall.msecsTo(alarm.next) : 1;
        if (left > 0 || (clockSet && left < -late * 1000)) {
            // New, or the clock or the time zone was changed: it is the hour that counts.
            if (alarm.next != next) {
                alarm.next = next;
                is.news = true;
            }
        } else {
            is.news = true;
            (left < -late * 1000 ? is.missedAlarms : is.alarms) << alarm;
            alarm.on = !alarm.days.isEmpty();
            alarm.next = alarm.on ? next : QDateTime();
        }
        if (alarm.on)
            is.wait = qMin(is.wait, qMax(1, now.wall.msecsTo(alarm.next)));
    }
    return is;
}

QJsonObject toJson(const Alarm &alarm)
{
    QJsonArray days;
    for (const int day : alarm.days)
        days << day;
    return {{u"id"_s, alarm.id}, {u"minutes"_s, alarm.minutes}, {u"days"_s, days}, {u"on"_s, alarm.on}, {u"next"_s, alarm.next.toUTC().toString(Qt::ISODate)}};
}

QJsonObject toJson(const Timer &timer)
{
    return {{u"id"_s, timer.id}, {u"seconds"_s, timer.seconds}, {u"ends"_s, timer.ends.toUTC().toString(Qt::ISODateWithMs)}, {u"endsUp"_s, timer.endsUp}, {u"start"_s, timer.start}};
}

bool fromJson(const QJsonObject &from, Alarm &alarm)
{
    alarm.id = from["id"_L1].toInt();
    alarm.minutes = from["minutes"_L1].toInt(-1);
    alarm.on = from["on"_L1].toBool(true);
    alarm.next = QDateTime::fromString(from["next"_L1].toString(), Qt::ISODate);
    alarm.days.clear();
    for (const auto &day : from["days"_L1].toArray())
        if (const int one = day.toInt(); one >= 1 && one <= 7 && !alarm.days.contains(one))
            alarm.days << one;
    std::sort(alarm.days.begin(), alarm.days.end());
    return alarm.minutes >= 0 && alarm.minutes < 24 * 60;
}

bool fromJson(const QJsonObject &from, Timer &timer)
{
    timer.id = from["id"_L1].toInt();
    timer.seconds = from["seconds"_L1].toInt();
    timer.ends = QDateTime::fromString(from["ends"_L1].toString(), Qt::ISODateWithMs);
    timer.endsUp = from["endsUp"_L1].toInteger();
    timer.start = from["start"_L1].toString();
    return timer.seconds > 0 && timer.seconds <= 24 * 3600 && timer.ends.isValid();
}

}
