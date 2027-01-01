#include "ear.h"

using namespace std::chrono_literals;

/// A screen that goes on this soon after another call came in was lit for that call, and not by a button.
static constexpr Ear::Time forTheCall = 3s;
/// After a call the phone may stay covered, in a pocket. The sensor is not kept awake for longer than this.
static constexpr Ear::Time afterwards = 30s;

Ear::Do Ear::talking(bool yes, Time now)
{
    m_talking = yes;
    return look(now);
}

Ear::Do Ear::loud(bool yes, Time now)
{
    m_loud = yes;
    return look(now);
}

Ear::Do Ear::look(Time now)
{
    const bool watching = m_talking && !m_loud;
    if (watching == m_watching)
        return Nothing;
    m_watching = watching;
    m_over.reset();
    if (watching) {
        if (!m_dark && m_near == true) {
            m_dark = true;
            return Off;
        }
        return Nothing;
    }
    if (!m_dark) {
        m_near.reset(); // Nobody asks the sensor any more, so what it said last is old by the next call.
        return Nothing;
    }
    if (m_talking) { // The loudspeaker was switched on, and that has to be seen.
        m_dark = false;
        return On;
    }
    // The other side hung up. At the ear a lit screen would be touched by the cheek.
    m_over = now;
    return Nothing;
}

Ear::Do Ear::near(std::optional<bool> yes)
{
    const auto before = m_near;
    m_near = yes;
    if (yes == true) {
        // Only as it comes near. Somebody who lit the screen with the button wants to see it.
        if (!m_watching || m_dark || before == true)
            return Nothing;
        m_dark = true;
        return Off;
    }
    // Away, or no longer known. A phone that stays dark for a lost sensor can't even hang up.
    if (!m_dark)
        return Nothing;
    m_dark = false;
    m_over.reset();
    return On;
}

Ear::Do Ear::screen(bool on, Time now)
{
    if (!on || !m_dark)
        return Nothing;
    if (m_watching && m_near == true && m_rang && now - *m_rang < forTheCall)
        return Off;
    m_dark = false;
    m_over.reset();
    return Nothing;
}

Ear::Do Ear::later(Time now)
{
    if (const auto end = due(); end && now >= *end) {
        // It stays dark, as after any other call in a pocket. The button lights it.
        m_dark = false;
        m_over.reset();
        m_near.reset();
    }
    return Nothing;
}

std::optional<Ear::Time> Ear::due() const
{
    return m_over ? std::optional(*m_over + afterwards) : std::nullopt;
}
