#include "music.h"
#include "decide.h"
#include <PulseAudioQt/Client>
#include <PulseAudioQt/Context>
#include <PulseAudioQt/SinkInput>
#include <QCoreApplication>
#include <QFile>
#include <opusfile.h>
#include <pulse/pulseaudio.h>

using namespace Qt::StringLiterals;

namespace {
constexpr int rate = 48000; // Opus knows no other.
constexpr float in = 4, out = 0.8; // Seconds. It comes slowly, and is gone before a film speaks.
constexpr pa_sample_spec spec{PA_SAMPLE_FLOAT32NE, rate, 2};
}

Music::Music(const QStringList &files, QObject *parent)
    : QObject(parent)
    , m_settings(u"crumpet-home"_s, u"settings"_s)
{
    for (const QString &file : files)
        if (!m_file)
            m_file = op_open_file(QFile::encodeName(file).constData(), nullptr);
    if (!m_file)
        return;
    m_level = decide::musicLevel(volume());
    // Between two songs or two episodes it is quiet for a moment. That is no reason to start.
    m_soon.setSingleShot(true);
    m_soon.setInterval(3000);
    connect(&m_soon, &QTimer::timeout, this, [this] {
        m_plays = true;
        settle();
    });

    auto *context = PulseAudioQt::Context::instance();
    const auto follow = [this](PulseAudioQt::SinkInput *one) {
        connect(one, &PulseAudioQt::SinkInput::corkedChanged, this, &Music::listen);
        connect(one, &PulseAudioQt::SinkInput::mutedChanged, this, &Music::listen);
        connect(one, &PulseAudioQt::SinkInput::clientChanged, this, &Music::listen);
        listen();
    };
    connect(context, &PulseAudioQt::Context::sinkInputAdded, this, follow);
    connect(context, &PulseAudioQt::Context::sinkInputRemoved, this, &Music::listen);
    const auto all = context->sinkInputs();
    for (auto *one : all)
        follow(one);

    // A thread of its own, so that a page that takes long to draw does not make it stutter.
    m_loop = pa_threaded_mainloop_new();
    pa_threaded_mainloop_start(m_loop);
    connectSound();
}

Music::~Music()
{
    if (m_loop) {
        pa_threaded_mainloop_stop(m_loop);
        if (m_stream)
            pa_stream_unref(m_stream);
        if (m_context) {
            pa_context_set_state_callback(m_context, nullptr, nullptr);
            pa_context_disconnect(m_context);
            pa_context_unref(m_context);
        }
        pa_threaded_mainloop_free(m_loop);
    }
    if (m_file)
        op_free(m_file);
}

void Music::setOn(bool on)
{
    m_settings.setValue(u"music"_s, on);
    settle();
}

void Music::setVolume(int percent)
{
    m_settings.setValue(u"music-volume"_s, qBound(0, percent, 100));
    m_level = decide::musicLevel(volume());
    settle();
}

void Music::setFits(bool fits)
{
    if (fits == m_fits)
        return;
    m_fits = fits;
    settle();
}

/// Looks whether any other program has a sound going.
void Music::listen()
{
    const QString own = QString::number(QCoreApplication::applicationPid());
    const auto all = PulseAudioQt::Context::instance()->sinkInputs();
    const bool others = std::any_of(all.cbegin(), all.cend(), [&](const PulseAudioQt::SinkInput *one) {
        const auto id = u"application.process.id"_s;
        // Before its client is known it may well be this program's.
        return !one->isCorked() && !one->isMuted() && one->client()
            && one->client()->properties().value(id, one->properties().value(id)).toString() != own;
    });
    if (others == m_others)
        return;
    m_others = others;
    settle();
}

void Music::settle()
{
    const bool may = m_file && on() && volume() > 0 && m_fits && !m_others;
    if (!may) {
        m_soon.stop();
        m_plays = false;
    } else if (!m_plays && !m_soon.isActive()) {
        m_soon.start();
    }
    if (m_plays != m_wanted) {
        m_wanted = m_plays;
        if (m_plays && m_loop) {
            pa_threaded_mainloop_lock(m_loop);
            if (m_stream && pa_stream_get_state(m_stream) == PA_STREAM_READY)
                if (auto *asked = pa_stream_cork(m_stream, false, nullptr, nullptr))
                    pa_operation_unref(asked);
            pa_threaded_mainloop_unlock(m_loop);
        }
    }
    Q_EMIT changed();
}

/// Under the lock of the loop, or before anything else knows of the context.
void Music::connectSound()
{
    pa_threaded_mainloop_lock(m_loop);
    if (m_stream) {
        pa_stream_set_state_callback(m_stream, nullptr, nullptr);
        pa_stream_set_write_callback(m_stream, nullptr, nullptr);
        pa_stream_unref(m_stream);
        m_stream = nullptr;
    }
    if (m_context) {
        pa_context_set_state_callback(m_context, nullptr, nullptr);
        pa_context_unref(m_context);
    }
    m_context = pa_context_new(pa_threaded_mainloop_get_api(m_loop), "crumpet-home-music");
    pa_context_set_state_callback(m_context, [](pa_context *context, void *self) {
        auto *music = static_cast<Music *>(self);
        const auto state = pa_context_get_state(context);
        if (state == PA_CONTEXT_READY)
            music->openStream();
        // The sound server went away, or is not there yet.
        else if (state == PA_CONTEXT_FAILED || state == PA_CONTEXT_TERMINATED)
            QMetaObject::invokeMethod(music, [music] { QTimer::singleShot(5000, music, &Music::connectSound); });
    }, this);
    pa_context_connect(m_context, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr);
    pa_threaded_mainloop_unlock(m_loop);
}

void Music::openStream()
{
    auto *about = pa_proplist_new();
    pa_proplist_sets(about, PA_PROP_MEDIA_ROLE, "music");
    m_stream = pa_stream_new_with_proplist(m_context, "Home screen", &spec, nullptr, about);
    pa_proplist_free(about);
    if (!m_stream)
        return;
    m_loud = 0;
    pa_stream_set_state_callback(m_stream, [](pa_stream *stream, void *self) {
        // It may have been asked for before it was there.
        if (pa_stream_get_state(stream) == PA_STREAM_READY && static_cast<Music *>(self)->m_wanted)
            if (auto *asked = pa_stream_cork(stream, false, nullptr, nullptr))
                pa_operation_unref(asked);
    }, this);
    pa_stream_set_write_callback(m_stream, [](pa_stream *, size_t bytes, void *self) { static_cast<Music *>(self)->give(bytes); }, this);
    // A fifth of a second: enough not to stutter, and little enough to stop when it should.
    constexpr uint32_t any = uint32_t(-1);
    const pa_buffer_attr buffer{any, uint32_t(pa_usec_to_bytes(200000, &spec)), any, any, any};
    pa_stream_connect_playback(m_stream, nullptr, &buffer, pa_stream_flags_t(PA_STREAM_START_CORKED | PA_STREAM_ADJUST_LATENCY), nullptr, nullptr);
}

/// In the sound's own thread, whenever it wants more.
void Music::give(size_t bytes)
{
    // Silent, and to stay so: the sound card can rest, and the music goes on here next time.
    if (!m_wanted && m_loud == 0) {
        if (auto *asked = pa_stream_cork(m_stream, true, nullptr, nullptr))
            pa_operation_unref(asked);
        // It is asked again only once it goes on, so what it wanted now is given as silence.
        const QByteArray silence(qsizetype(bytes), 0);
        pa_stream_write(m_stream, silence.constData(), bytes, nullptr, 0, PA_SEEK_RELATIVE);
        return;
    }
    float sound[5760 * 2]; // The longest that Opus gives at once.
    size_t frames = bytes / pa_frame_size(&spec);
    int empty = 0;
    while (frames > 0) {
        const int got = op_read_float_stereo(m_file, sound, int(qMin(frames * 2, std::size(sound))));
        if (got <= 0) {
            // The end, where its start goes on without a gap. A damaged file would never come to one.
            if (got == OP_HOLE)
                continue;
            if (++empty > 1 || op_pcm_seek(m_file, 0) != 0)
                break;
            continue;
        }
        empty = 0;
        const float aim = m_wanted ? 1 : 0, step = m_wanted ? 1 / (in * rate) : 1 / (out * rate), level = m_level;
        for (int i = 0; i < got; ++i) {
            m_loud = m_loud < aim ? qMin(aim, m_loud + step) : qMax(aim, m_loud - step);
            // A moved slider is followed within a few hundredths of a second, or it would crackle.
            m_near += (level - m_near) * 0.001f;
            const float gain = m_near * m_loud * m_loud;
            sound[2 * i] *= gain;
            sound[2 * i + 1] *= gain;
        }
        pa_stream_write(m_stream, sound, size_t(got) * pa_frame_size(&spec), nullptr, 0, PA_SEEK_RELATIVE);
        frames -= size_t(got);
    }
}
