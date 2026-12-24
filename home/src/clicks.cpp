#include "clicks.h"
#include <QTimer>
#include <QtMath>
#include <pulse/glib-mainloop.h>
#include <pulse/pulseaudio.h>

using namespace Qt::StringLiterals;

namespace {
constexpr int rate = 48000;
const QStringList all{u"move"_s, u"ok"_s, u"back"_s, u"edge"_s};
struct Note { double pitch, starts, lasts, loud; };
QByteArray idOf(const QString &name) { return "crumpet-" + name.toLatin1(); }
}

QByteArray Clicks::make(const QString &name)
{
    // Pitch in hertz, times in seconds. "move" is heard most, so it is the shortest and softest.
    // All are F sharp or B, which sit well in the music of the home screen. That is in B major, so a
    // D, a G or an A would rub against it.
    static const QHash<QString, QList<Note>> notes{
        {u"move"_s, {{740, 0, 0.045, 0.10}}},
        {u"ok"_s, {{740, 0, 0.07, 0.16}, {988, 0.045, 0.13, 0.16}}},
        {u"back"_s, {{740, 0, 0.07, 0.14}, {494, 0.045, 0.12, 0.14}}},
        {u"edge"_s, {{185, 0, 0.08, 0.22}}},
    };
    const auto parts = notes.value(name);
    double ends = 0;
    for (const Note &note : parts)
        ends = qMax(ends, note.starts + note.lasts);
    QByteArray sound;
    for (int i = 0; i < ends * rate; ++i) {
        double value = 0;
        for (const Note &note : parts) {
            const double at = double(i) / rate - note.starts;
            if (at < 0 || at >= note.lasts)
                continue;
            // Comes up within 3 ms and dies away to nothing, or it would crack.
            const double left = 1 - at / note.lasts, shape = qMin(1.0, at / 0.003) * left * left;
            const double turn = 2 * M_PI * note.pitch * at;
            value += note.loud * shape * (qSin(turn) + 0.25 * qSin(2 * turn) + 0.08 * qSin(3 * turn));
        }
        const qint16 sample = qRound(qBound(-1.0, value, 1.0) * 32767);
        sound.append(reinterpret_cast<const char *>(&sample), sizeof sample);
    }
    return sound;
}

Clicks::Clicks(QObject *parent)
    : QObject(parent)
{
    m_loop = pa_glib_mainloop_new(nullptr);
    hand();
}

Clicks::~Clicks()
{
    if (m_context) {
        pa_context_set_state_callback(m_context, nullptr, nullptr);
        pa_context_disconnect(m_context);
        pa_context_unref(m_context);
    }
    pa_glib_mainloop_free(m_loop);
}

/// The sound server gets them once and keeps them, so that one plays the moment it is asked for.
void Clicks::hand()
{
    m_context = pa_context_new(pa_glib_mainloop_get_api(m_loop), "crumpet-home-clicks");
    pa_context_set_state_callback(m_context, [](pa_context *context, void *self) {
        const auto state = pa_context_get_state(context);
        if (state == PA_CONTEXT_READY) {
            for (const QString &name : all) {
                const pa_sample_spec spec{PA_SAMPLE_S16LE, rate, 1};
                const QByteArray sound = make(name);
                pa_stream *stream = pa_stream_new(context, idOf(name).constData(), &spec, nullptr);
                if (!stream)
                    continue;
                pa_stream_set_state_callback(stream, [](pa_stream *stream, void *data) {
                    auto *sound = static_cast<QByteArray *>(data);
                    const auto state = pa_stream_get_state(stream);
                    if (state == PA_STREAM_READY) {
                        pa_stream_write(stream, sound->constData(), sound->size(), nullptr, 0, PA_SEEK_RELATIVE);
                        pa_stream_finish_upload(stream);
                    } else if (state == PA_STREAM_TERMINATED || state == PA_STREAM_FAILED) {
                        pa_stream_set_state_callback(stream, nullptr, nullptr);
                        delete sound;
                        pa_stream_unref(stream);
                    }
                }, new QByteArray(sound));
                pa_stream_connect_upload(stream, sound.size());
            }
        } else if (state == PA_CONTEXT_FAILED || state == PA_CONTEXT_TERMINATED) {
            // The sound server went away, or is not there yet. Not from in here: it is still in use.
            auto *clicks = static_cast<Clicks *>(self);
            QTimer::singleShot(5000, clicks, [clicks] {
                pa_context_set_state_callback(clicks->m_context, nullptr, nullptr);
                pa_context_unref(clicks->m_context);
                clicks->hand();
            });
        }
    }, this);
    pa_context_connect(m_context, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr);
}

void Clicks::play(const QString &name)
{
    if (!all.contains(name) || pa_context_get_state(m_context) != PA_CONTEXT_READY)
        return;
    if (auto *asked = pa_context_play_sample(m_context, idOf(name).constData(), nullptr, PA_VOLUME_NORM, nullptr, nullptr))
        pa_operation_unref(asked);
}
