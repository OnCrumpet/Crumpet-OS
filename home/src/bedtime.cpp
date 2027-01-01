#include "bedtime.h"
#include <QFile>
#include <QSaveFile>
#include <ctime>
#include <utility>

namespace {
constexpr qint64 minute = 60000;
constexpr int most = 12 * 60;
/// Longer than the "5 more minutes" of an alarm, which would otherwise find the device asleep.
constexpr qint64 after = 7 * minute;
}

qint64 Bedtime::monotonic()
{
    timespec time;
    clock_gettime(CLOCK_MONOTONIC, &time);
    return qint64(time.tv_sec) * 1000 + time.tv_nsec / 1000000;
}

Bedtime::Bedtime(const QString &file, std::function<qint64()> now, QObject *parent)
    : QObject(parent)
    , m_file(file)
    , m_now(std::move(now))
{
    m_ticks.setInterval(1000);
    connect(&m_ticks, &QTimer::timeout, this, &Bedtime::look);
    QFile kept(m_file);
    if (!kept.open(QIODevice::ReadOnly))
        return;
    const QList<QByteArray> parts = kept.readAll().trimmed().split(' ');
    const int chosen = parts.value(0).toInt();
    const qint64 end = parts.value(1).toLongLong(), left = end - m_now();
    // One that ended while nobody counted would turn the TV off without a word.
    if (parts.size() != 2 || chosen <= 0 || chosen > most || left <= 0 || left > most * minute)
        return;
    m_chosen = chosen;
    m_end = qMax(end, m_now() + minute);
    m_ticks.start();
}

int Bedtime::left() const
{
    return m_chosen ? int(qMax<qint64>(1, (m_end - m_now() + minute - 1) / minute)) : 0;
}

void Bedtime::set(int minutes)
{
    m_chosen = qBound(0, minutes, most);
    m_end = m_now() + m_chosen * minute;
    keep();
    if (m_chosen)
        m_ticks.start();
    else
        m_ticks.stop();
    m_said = left();
    m_saidSoon = soon();
    Q_EMIT changed();
}

void Bedtime::setWaits(bool waits)
{
    if (m_waits == waits)
        return;
    m_waits = waits;
    look();
    Q_EMIT changed();
}

void Bedtime::look()
{
    if (!m_chosen)
        return;
    if (m_waits && m_end < m_now() + after) {
        m_end = m_now() + after;
        keep();
    }
    if (m_end <= m_now()) {
        set(0);
        Q_EMIT over();
        return;
    }
    // Not every second: what shows the minutes would be made anew each time.
    if (m_said == left() && m_saidSoon == soon())
        return;
    m_said = left();
    m_saidSoon = soon();
    Q_EMIT changed();
}

void Bedtime::keep()
{
    if (!m_chosen) {
        QFile::remove(m_file);
        return;
    }
    QSaveFile file(m_file);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QByteArray::number(m_chosen) + ' ' + QByteArray::number(m_end));
        file.commit();
    }
}
