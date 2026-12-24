#include "swipe.h"
#include <cmath>

static constexpr qint64 moment = 90;

void Swipe::begin(QPointF at, qint64 now)
{
    m_from = at;
    m_seen = {{at, now}};
}

void Swipe::move(QPointF at, qint64 now)
{
    m_seen << Seen{at, now};
    // One older than the moment stays, to measure from.
    while (m_seen.size() > 2 && now - m_seen.at(1).when > moment)
        m_seen.removeFirst();
}

QPointF Swipe::speed(qint64 now) const
{
    if (m_seen.isEmpty())
        return {};
    const Seen last = m_seen.constLast();
    for (const Seen &seen : m_seen)
        if (now - seen.when <= moment && last.when > seen.when)
            return (last.at - seen.at) * 1000.0 / std::max<qint64>(now - seen.when, 1);
    // A single quick push can have its only two places further apart than a moment.
    const Seen first = m_seen.constFirst();
    if (last.when > first.when && now - last.when <= moment / 2)
        return (last.at - first.at) * 1000.0 / (last.when - first.when);
    return {};
}

bool Swipe::rests(qint64 now) const
{
    const QPointF fast = speed(now);
    return -gone().y() > 90 && std::hypot(fast.x(), fast.y()) < 110;
}

Swipe::Means Swipe::end(qint64 now) const
{
    const QPointF way = gone(), fast = speed(now);
    const double up = -way.y(), side = std::abs(way.x());
    const bool sideways = side > up * 1.2 && (side > 70 || (side > 18 && std::abs(fast.x()) > 350));
    // Taken back in the end: a finger that turns round has changed its mind.
    if (sideways && way.x() * fast.x() >= 0)
        return way.x() > 0 ? Older : Newer;
    if (rests(now))
        return Switcher;
    if (fast.y() > 200 || sideways)
        return Nothing;
    return up > 110 || (up > 14 && -fast.y() > 250) ? Home : Nothing;
}
