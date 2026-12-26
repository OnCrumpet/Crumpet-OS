// Tells speech from quiet in what a microphone hears, so that nobody has to press when they are done.
#pragma once
#include <QByteArray>
#include <deque>

class Ear
{
public:
    enum State { Waits, Hears, Done, Nothing };
    /// Takes more sound: 16 bits, 16000 a second, one channel.
    State hear(const QByteArray &sound);
    /// How loud it is now, from 0 to 1, for the picture of it.
    double level() const { return m_level; }
    /// From just before the first word to the end, as a WAV file. Empty while nothing was said.
    QByteArray wav() const;
    /// Whoever presses OK is done.
    State finish();

    static constexpr int rate = 16000, piece = rate / 50; ///< 20 ms
    // In pieces: how long it waits for a word, how long a sentence may be, and the quiet that ends it.
    static constexpr int patience = 350, longest = 400, pause = 50, before = 20;

private:
    void step(double loud);
    QByteArray m_all, m_rest;
    std::deque<bool> m_last;
    State m_state = Waits;
    bool m_woke = false;
    double m_level = 0, m_quiet = -1;
    int m_pieces = 0, m_from = 0, m_silent = 0;
};
