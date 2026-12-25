#include "steps.h"

bool Steps::finds(QByteArrayView start)
{
    const auto at = [start](qsizetype place) { return place < start.size() ? uchar(start[place]) : 0; };
    // MPEG-TS, in packets of 188 bytes, or of 192 on a camcorder. A mark starts each of them.
    if ((at(0) == 0x47 && at(188) == 0x47) || (at(4) == 0x47 && at(196) == 0x47))
        return false;
    // MPEG-PS, as on a DVD, and the bare film without anything around it.
    return !(at(0) == 0 && at(1) == 0 && at(2) == 1 && (at(3) == 0xba || at(3) == 0xb3));
}

void Steps::step(int by, qint64 duration, bool held)
{
    // One that never came, as in a damaged film, does not hold up the others for ever.
    // Asking again earlier would make a slow device start again with the same one, and never end.
    if (m_by && m_since.elapsed() < m_patience) {
        if (!held)
            m_waiting += by;
        return;
    }
    if (m_by) // What waited for that one was for a picture that nobody saw.
        m_waiting = 0;
    if (m_start < 0 || (by > 0 && m_start == m_last)) {
        m_waiting = 0;
        return;
    }
    m_by = by;
    m_duration = duration;
    m_further = 1;
    m_place = by > 0 ? qMax(m_start, m_end) / 1000 : m_start / 1000;
    ask();
}

void Steps::ask()
{
    // The length is rounded down, and the last picture can start within that last millisecond.
    const qint64 place = qBound(qint64(0), m_place + m_by * m_further, m_duration + 1);
    if ((place - m_place) * m_by <= 0) { // The first or the last picture.
        stop();
        return;
    }
    m_place = place;
    m_since.start();
    Q_EMIT go(place);
}

void Steps::shown(qint64 start, qint64 end)
{
    const bool same = start == m_start, wrong = m_by && (start - m_start) * m_by < 0;
    m_start = start;
    m_end = end;
    if (!m_by)
        return;
    if (wrong) {
        stop();
        Q_EMIT lost();
        return;
    }
    // Between two pictures there can be a gap that belongs to neither.
    if (same && m_further < 1000) {
        m_further *= 2;
        ask();
        return;
    }
    m_by = 0;
    if (const int next = m_waiting > 0 ? 1 : m_waiting < 0 ? -1 : 0) {
        m_waiting -= next;
        step(next, m_duration);
    }
}

void Steps::nothing()
{
    if (!m_by)
        return;
    const bool forwards = m_by > 0;
    stop();
    if (forwards)
        m_last = m_start;
    Q_EMIT go(m_start / 1000 + 1);
}
