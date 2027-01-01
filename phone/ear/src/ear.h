// Decides when the screen goes off because the phone is at the ear, and when it comes back. It only hears what
// happened, and knows no sensor, no modem and no screen, so that the tests can use it alone.
#pragma once
#include <chrono>
#include <optional>

class Ear
{
public:
    using Time = std::chrono::milliseconds; // since any fixed moment
    enum Do { Nothing, Off, On };

    /// Somebody is called or talked to. One that only rings does not count: whoever takes it looks at the screen.
    Do talking(bool yes, Time now);
    /// The loudspeaker is on. The phone lies somewhere then, and a hand over it must not darken it.
    Do loud(bool yes, Time now);
    /// What the sensor says. Nothing: there is none, it went away, or it has not said yet.
    Do near(std::optional<bool> yes, Time now);
    /// Another call came in. Whoever shows it lights the screen, also at the ear.
    void rings(Time now) { m_rang = now; }
    /// The screen changed, by our wish or another's.
    Do screen(bool on, Time now);
    /// Time went by. To be called after `due`.
    Do later(Time now);

    /// Whether the sensor is wanted now.
    bool wanted() const { return m_watching || m_dark; }
    /// When `later` is wanted, if at all.
    std::optional<Time> due() const;

private:
    Do look(Time now);
    bool m_talking = false, m_loud = false, m_watching = false;
    bool m_dark = false; // and it was this that made it so
    std::optional<bool> m_near;
    std::optional<Time> m_rang, m_over, m_asked; // the last is when it was to go off
};
