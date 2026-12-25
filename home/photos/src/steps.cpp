#include "steps.h"

void Steps::step(int by, qint64 duration)
{
    // One that never came, as in a damaged film, does not hold up the others for ever.
    if (m_start < 0 || (m_by && m_since.elapsed() < 2000))
        return;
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
        m_by = 0;
        return;
    }
    m_place = place;
    m_since.start();
    Q_EMIT go(place);
}

void Steps::shown(qint64 start, qint64 end)
{
    const bool same = start == m_start;
    m_start = start;
    m_end = end;
    if (!m_by)
        return;
    // Between two pictures there can be a gap that belongs to neither.
    if (same && m_further < 1000) {
        m_further *= 2;
        ask();
    } else {
        m_by = 0;
    }
}
