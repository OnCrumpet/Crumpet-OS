#include "chime.h"
#include <QtMath>
#include <pulse/simple.h>

QByteArray Chime::phrase()
{
    // Pitch in hertz, when it starts and how long it rings, in seconds. A major sixth that opens
    // up, twice, then a rest: friendly, and it can still be told from the music of a film.
    struct Note { double pitch, starts, lasts, loud; };
    static const Note notes[] = {
        {523.25, 0.00, 0.9, 0.20}, {659.26, 0.18, 0.9, 0.20}, {880.00, 0.36, 1.3, 0.24},
        {523.25, 1.10, 0.9, 0.20}, {659.26, 1.28, 0.9, 0.20}, {1046.5, 1.46, 1.6, 0.24},
    };
    constexpr double lasts = 3.6;
    QByteArray sound;
    sound.reserve(int(lasts * rate) * 2);
    for (int i = 0; i < int(lasts * rate); ++i) {
        double value = 0;
        for (const Note &note : notes) {
            const double at = double(i) / rate - note.starts;
            if (at < 0 || at >= note.lasts)
                continue;
            // Struck like a bar of wood: up within 4 ms, and the higher tones die away first.
            const double left = 1 - at / note.lasts, turn = 2 * M_PI * note.pitch * at;
            value += note.loud * qMin(1.0, at / 0.004) * left * left * (qSin(turn) + 0.35 * qExp(-6 * at) * qSin(4 * turn) + 0.12 * qExp(-14 * at) * qSin(9.2 * turn));
        }
        const qint16 sample = qRound(qBound(-1.0, value, 1.0) * 32767);
        sound.append(reinterpret_cast<const char *>(&sample), sizeof sample);
    }
    return sound;
}

void Chime::start()
{
    if (m_on)
        return;
    // The last one may be on its way out. One that hangs in the sound server goes on from there.
    wait(2000);
    m_on = true;
    QThread::start();
}

void Chime::stop()
{
    m_on = false; // It ends by itself. Waiting would stop the clock if the sound server hangs.
}

void Chime::run()
{
    const QByteArray whole = phrase();
    const pa_sample_spec spec{PA_SAMPLE_S16LE, rate, 1};
    constexpr qsizetype piece = rate / 20 * 2; // a twentieth of a second, so that it stops at once
    const pa_buffer_attr little{quint32(-1), piece * 3, quint32(-1), quint32(-1), quint32(-1)};
    pa_simple *out = nullptr;
    QByteArray part(piece, 0);
    double loud = 0.25;
    for (qsizetype at = 0; m_on; at = (at + piece) % whole.size()) {
        if (!out && !(out = pa_simple_new(nullptr, "Crumpet OS", PA_STREAM_PLAYBACK, nullptr, "Alarm", &spec, nullptr, &little, nullptr))) {
            // No sound server yet, or it is starting again.
            for (int i = 0; i < 20 && m_on; ++i)
                msleep(100);
            continue;
        }
        const auto *from = reinterpret_cast<const qint16 *>(whole.constData() + at);
        auto *to = reinterpret_cast<qint16 *>(part.data());
        for (qsizetype i = 0; i < qMin(piece, whole.size() - at) / 2; ++i)
            to[i] = qint16(from[i] * loud);
        loud = qMin(1.0, loud + 0.75 / (20 * 20)); // all of it after twenty seconds
        if (pa_simple_write(out, part.constData(), piece, nullptr) < 0) {
            pa_simple_free(out);
            out = nullptr;
        }
    }
    if (out) {
        pa_simple_flush(out, nullptr);
        pa_simple_free(out);
    }
}
