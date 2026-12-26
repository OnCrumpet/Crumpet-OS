#include "trial.h"
#include <QDebug>
#include <QtMath>
#include <pulse/error.h>
#include <pulse/simple.h>

QByteArray Trial::notes()
{
    constexpr double starts[] = {0, 0.25, 0.5}, pitches[] = {523.25, 659.26, 783.99}, rings = 0.9;
    QByteArray sound;
    for (int i = 0; i < int((starts[2] + rings) * rate); ++i) {
        double value = 0;
        for (int note = 0; note < 3; ++note) {
            const double at = double(i) / rate - starts[note];
            if (at < 0 || at >= rings)
                continue;
            // Up within 4 ms and down to nothing, or it would crackle.
            const double left = 1 - at / rings;
            value += 0.25 * qMin(1.0, at / 0.004) * left * left * qSin(2 * M_PI * pitches[note] * at);
        }
        const qint16 sample = qRound(value * 32767);
        sound.append(reinterpret_cast<const char *>(&sample), sizeof sample);
    }
    return sound;
}

void Trial::play(const QString &output)
{
    stop();
    // The one before ends within a twentieth of a second. One that hangs in the sound server is
    // left alone, and nobody hears this one.
    if (!wait(500))
        return;
    m_output = output.toUtf8();
    m_on = true;
    start();
}

void Trial::run()
{
    const pa_sample_spec spec{PA_SAMPLE_S16LE, rate, 1};
    constexpr qsizetype piece = rate / 20 * 2;
    const pa_buffer_attr little{quint32(-1), piece * 3, quint32(-1), quint32(-1), quint32(-1)};
    int why = 0;
    pa_simple *out = pa_simple_new(nullptr, "Crumpet OS", PA_STREAM_PLAYBACK, m_output.constData(), "Test sound", &spec, nullptr, &little, &why);
    const QByteArray whole = notes();
    for (qsizetype at = 0; out && !why && m_on && at < whole.size(); at += piece)
        pa_simple_write(out, whole.constData() + at, qMin(piece, whole.size() - at), &why);
    if (out && !why && m_on)
        pa_simple_drain(out, &why);
    if (why)
        qWarning() << "No test sound out of" << m_output << pa_strerror(why);
    if (out)
        pa_simple_free(out);
}
