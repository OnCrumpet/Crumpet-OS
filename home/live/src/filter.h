// Lets through only what belongs to one channel, as a small broadcast of its own that a player understands.
#pragma once
#include "mux.h"

class Filter
{
public:
    explicit Filter(int program = 0) : m_program(program) {}
    /// Takes whole packets, and gives back those of the channel. PARTS: what the broadcast says it has.
    QByteArray pick(QByteArrayView packets, const std::optional<Parts> &parts);
    /// Its pictures came, and all of them were encrypted, whatever the lists say.
    bool encrypted() const { return m_locked > 200 && m_open == 0; }
private:
    int m_program, m_count = 0;
    qint64 m_locked = 0, m_open = 0;
};
