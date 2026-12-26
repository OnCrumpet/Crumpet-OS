#include "ear.h"
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <utility>

Ear::State Ear::hear(const QByteArray &sound)
{
    m_rest += sound;
    constexpr int bytes = piece * 2;
    qsizetype at = 0;
    for (; m_rest.size() - at >= bytes && (m_state == Waits || m_state == Hears); at += bytes) {
        double sum = 0, middle = 0;
        const char *from = m_rest.constData() + at;
        for (int i = 0; i < piece; ++i)
            middle += qFromLittleEndian<qint16>(from + 2 * i);
        middle /= piece; // Cheap microphones are never at zero.
        for (int i = 0; i < piece; ++i)
            sum += std::pow(qFromLittleEndian<qint16>(from + 2 * i) - middle, 2);
        m_all.append(from, bytes);
        step(std::sqrt(sum / piece) / 32768);
    }
    m_rest.remove(0, at);
    return m_state;
}

void Ear::step(double loud)
{
    ++m_pieces;
    m_level = std::clamp(1 + std::log10(std::max(loud, 1e-6)) / 2.5, 0.0, 1.0);
    // The quiet of this room: down at once, and up only slowly, as a fan may start. Speech pulls it up least.
    // Almost nothing in the first second is a microphone that still wakes up, not the quiet of the room. The
    // piece after it can be half of each.
    const bool wakes = loud < 0.0002 && m_pieces <= 50, woke = std::exchange(m_woke, wakes);
    if (!wakes && !woke) {
        if (m_quiet < 0 || loud < m_quiet)
            m_quiet = loud;
        else
            m_quiet += (loud - m_quiet) * (m_state == Hears ? 0.0005 : 0.01);
    }
    const bool speaks = loud > std::max(m_quiet * 3, 0.006);
    m_last.push_back(speaks);
    if (m_last.size() > 10)
        m_last.pop_front();
    if (m_state == Waits) {
        // A click of the remote is shorter than a word.
        if (std::count(m_last.begin(), m_last.end(), true) >= 6) {
            m_state = Hears;
            m_from = std::max(0, m_pieces - int(m_last.size()) - before);
            m_silent = 0;
        } else if (m_pieces >= patience)
            m_state = Nothing;
        return;
    }
    m_silent = speaks ? 0 : m_silent + 1;
    if (m_silent >= pause || m_pieces - m_from >= longest)
        m_state = Done;
}

Ear::State Ear::finish()
{
    if (m_state == Waits)
        m_state = Nothing;
    else if (m_state == Hears)
        m_state = Done;
    return m_state;
}

QByteArray Ear::wav() const
{
    if (m_state != Hears && m_state != Done)
        return {};
    const QByteArray sound = m_all.mid(m_from * piece * 2);
    const auto four = [](quint32 value) { value = qToLittleEndian(value); return QByteArray(reinterpret_cast<const char *>(&value), 4); };
    const auto two = [](quint16 value) { value = qToLittleEndian(value); return QByteArray(reinterpret_cast<const char *>(&value), 2); };
    return "RIFF" + four(36 + sound.size()) + "WAVEfmt " + four(16) + two(1) + two(1) + four(rate) + four(rate * 2) + two(2) + two(16) + "data" + four(sound.size()) + sound;
}
