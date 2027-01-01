#include "music.h"
#include "decide.h"
#include "night.h"
#include <PulseAudioQt/Client>
#include <PulseAudioQt/Context>
#include <PulseAudioQt/SinkInput>
#include <QCoreApplication>
#include <QFile>
#include <QtMath>
#include <opusfile.h>
#include <pulse/pulseaudio.h>
#include <time.h>

using namespace Qt::StringLiterals;

namespace {
constexpr int rate = Mix::rate;
constexpr int most = 5760; // The longest that Opus gives at once.
// Seconds. A file of the person's own comes slowly. Our piece has its own ways to begin, and only
// must not crackle. Both are gone before a film speaks.
constexpr float in = 4, soon = 0.25, out = 0.8;
constexpr double longAgo = 600; // After so many seconds of silence it opens anew.
// Half beats are a third of a second apart, and a note of the harp rings for three seconds.
constexpr int harpNotes = 12;
/// Seconds that also pass while the device sleeps.
double now()
{
    timespec time{};
    clock_gettime(CLOCK_BOOTTIME, &time);
    return double(time.tv_sec) + double(time.tv_nsec) / 1e9;
}
constexpr pa_sample_spec spec{PA_SAMPLE_FLOAT32NE, rate, 2};
}

Music::Track Music::open(const QString &path)
{
    Track track{{op_open_file(QFile::encodeName(path).constData(), nullptr), op_free}};
    if (track.file)
        track.length = op_pcm_total(track.file.get(), -1);
    if (track.length <= 0)
        track.file.reset();
    return track;
}

/// The next samples from a place in the loop, past its end too. False when the file is damaged.
bool Music::read(Track &track, qint64 place, float *sound, int frames)
{
    auto *file = track.file.get();
    // A layer that was not heard for a while is somewhere else.
    if (track.place != place && op_pcm_seek(file, place) != 0)
        return false;
    track.place = place;
    for (int have = 0, empty = 0; have < frames;) {
        const qint64 left = track.length - track.place;
        const int got = left > 0 ? op_read_float_stereo(file, sound + 2 * have, int(qMin<qint64>(frames - have, left)) * 2) : 0;
        if (got == OP_HOLE)
            continue;
        if (got > 0) {
            have += got;
            track.place += got;
            empty = 0;
        } else if (++empty > 1 || op_pcm_seek(file, 0) != 0) {
            // The end, where its start goes on without a gap. A damaged file would never come to one.
            track.place = -1;
            return false;
        } else {
            track.place = 0;
        }
    }
    return true;
}

Music::Music(const QString &own, const QString &layers, QObject *parent)
    : QObject(parent)
    , m_settings(u"crumpet-home"_s, u"settings"_s)
{
    if (Track one = open(own); one.file) {
        m_tracks.push_back(std::move(one));
    } else {
        QFile timing(layers + u"/beats.json"_s);
        const Beats beats = timing.open(QFile::ReadOnly) ? Beats::read(timing.readAll()) : Beats();
        for (const char *name : Mix::names)
            if (Track layer = open(layers + u'/' + QLatin1String(name) + u".ogg"_s); beats.good() && layer.length == beats.length)
                m_tracks.push_back(std::move(layer));
        QFile between(layers + u"/changes/changes.json"_s);
        Changes changes = between.open(QFile::ReadOnly) ? Changes::read(between.readAll(), beats) : Changes();
        bool all = m_tracks.size() == Mix::Layers && changes.good();
        for (int i = 0; all && i < Mix::Sounds; ++i) {
            const auto sound = Mix::Sound(i);
            const int notes = sound == Mix::HarpNotes ? harpNotes : sound == Mix::Opening ? 1 : 2;
            for (int j = 0; all && j < notes; ++j) {
                Track track = open(layers + u"/changes/"_s + QLatin1String(Mix::soundNames[size_t(i)]) + u".ogg"_s);
                all = track.file && track.length >= changes.needs(sound);
                m_voices[size_t(i)].push_back({std::move(track)});
            }
        }
        // With one missing, or of another length, the rest would not be the piece any more.
        if (all)
            m_mix = std::make_unique<Mix>(beats, std::move(changes));
        else {
            qWarning() << "No music: something in" << layers << "is missing or doesn't fit together";
            m_tracks.clear();
        }
        const std::array chimes{std::pair{Mix::Finished, u"/chime-finished.ogg"_s}, std::pair{Mix::Failed, u"/chime-failed.ogg"_s}};
        for (const auto &[which, name] : chimes) {
            Track chime = open(layers + name);
            // They are short. Anything else is no chime.
            if (!chime.file || chime.length > 10 * rate)
                continue;
            m_chimes[which].resize(size_t(chime.length) * 2);
            if (!read(chime, 0, m_chimes[which].data(), int(chime.length)))
                m_chimes[which].clear();
        }
    }
    if (m_tracks.empty())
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

void Music::setScene(const QString &scene)
{
    if (scene == m_scene)
        return;
    m_scene = scene;
    moment();
}

void Music::setPercent(int percent)
{
    if (percent == m_percent)
        return;
    m_percent = percent;
    moment();
}

/// Tells the mix, which the sound's own thread is reading.
void Music::moment()
{
    if (m_mix) {
        const auto scene = m_scene == u"settings"_s ? Mix::Settings : m_scene == u"child"_s ? Mix::Child : m_scene == u"alone"_s ? Mix::Alone
            : m_scene == u"typing"_s ? Mix::Typing : m_scene == u"left"_s ? Mix::Left : Mix::Home;
        pa_threaded_mainloop_lock(m_loop);
        m_mix->moment(scene, m_percent);
        pa_threaded_mainloop_unlock(m_loop);
    }
    Q_EMIT changed();
}

void Music::installed(bool well)
{
    if (!m_mix)
        return;
    pa_threaded_mainloop_lock(m_loop);
    const bool heard = m_going;
    if (heard)
        m_mix->over(well);
    pa_threaded_mainloop_unlock(m_loop);
    if (heard)
        m_percent = -1;
    else
        setPercent(-1);
}

/// Looks whether any other program has a sound going.
void Music::listen()
{
    const QString own = QString::number(QCoreApplication::applicationPid());
    const auto all = PulseAudioQt::Context::instance()->sinkInputs();
    const bool others = std::any_of(all.cbegin(), all.cend(), [&](const PulseAudioQt::SinkInput *one) {
        const auto id = u"application.process.id"_s;
        // Before its client is known it may well be this program's.
        // What makes loud sounds softer hands on what others play, and nothing of its own.
        return !one->isCorked() && !one->isMuted() && one->client() && !Night::isPart(one->properties().value(u"node.name"_s).toString())
            && one->client()->properties().value(id, one->properties().value(id)).toString() != own;
    });
    if (others == m_others)
        return;
    m_others = others;
    settle();
}

void Music::settle()
{
    const bool may = able() && on() && volume() > 0 && m_fits && !m_others;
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
    if (m_going)
        m_silent = now();
    m_going = false;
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
        m_ringing = nullptr;
        if (m_going)
            m_silent = now();
        m_going = false;
        if (m_mix)
            m_mix->rest();
        if (auto *asked = pa_stream_cork(m_stream, true, nullptr, nullptr))
            pa_operation_unref(asked);
        // It is asked again only once it goes on, so what it wanted now is given as silence.
        const QByteArray silence(qsizetype(bytes), 0);
        pa_stream_write(m_stream, silence.constData(), bytes, nullptr, 0, PA_SEEK_RELATIVE);
        return;
    }
    if (m_mix && !m_going) {
        m_mix->begin(m_silent < 0 || now() - m_silent > longAgo);
        m_going = true;
    }
    float sound[most * 2];
    for (size_t left = bytes / pa_frame_size(&spec); left > 0;) {
        const int frames = int(qMin<size_t>(left, most));
        mix(sound, frames);
        const float aim = m_wanted ? 1 : 0, step = m_wanted ? 1 / ((m_mix ? soon : in) * rate) : 1 / (out * rate), level = m_level;
        for (int i = 0; i < frames; ++i) {
            m_loud = m_loud < aim ? qMin(aim, m_loud + step) : qMax(aim, m_loud - step);
            // A moved slider is followed within a few hundredths of a second, or it would crackle.
            m_near += (level - m_near) * 0.001f;
            const float gain = m_near * m_loud * m_loud;
            sound[2 * i] *= gain;
            sound[2 * i + 1] *= gain;
        }
        pa_stream_write(m_stream, sound, size_t(frames) * pa_frame_size(&spec), nullptr, 0, PA_SEEK_RELATIVE);
        left -= size_t(frames);
    }
}

/// The next samples of all that is heard now. A file that cannot be read is silence.
void Music::mix(float *sound, int frames)
{
    if (!m_mix) {
        Track &own = m_tracks.front();
        if (!read(own, qMax<qint64>(own.place, 0), sound, frames))
            std::fill_n(sound, 2 * frames, 0.f);
        return;
    }
    std::fill_n(sound, 2 * frames, 0.f);
    float one[most * 2];
    // The ambience first, as it can go behind a wall.
    for (const bool ambience : {true, false}) {
        for (int i = 0; i < Mix::Layers; ++i) {
            const auto layer = Mix::Layer(i);
            if ((layer == Mix::Ambience || layer == Mix::AmbienceAlone) != ambience || !m_mix->sounds(layer, frames) || !read(m_tracks[size_t(i)], m_mix->place(), one, frames))
                continue;
            for (int j = 0; j < frames; ++j) {
                const float gain = m_mix->gain(layer, j);
                sound[2 * j] += one[2 * j] * gain;
                sound[2 * j + 1] += one[2 * j + 1] * gain;
            }
        }
        if (ambience)
            wall(sound, frames);
    }
    once(sound, frames);
    int from = 0;
    if (const auto chime = m_mix->chime(frames, &from); chime != Mix::None) {
        m_ringing = &m_chimes[chime];
        m_rung = 0;
    }
    for (size_t j = size_t(from) * 2; m_ringing && j < size_t(frames) * 2; ++j) {
        if (m_rung == m_ringing->size())
            m_ringing = nullptr;
        else
            sound[j] += (*m_ringing)[m_rung++];
    }
    m_mix->advance(frames);
}

/// The endings, the opening and the notes of the harp.
void Music::once(float *sound, int frames)
{
    float one[most * 2];
    const auto &all = m_mix->once();
    for (const auto &now : all) {
        int ahead = 0;
        qint64 place = 0;
        const int many = m_mix->part(now, frames, &ahead, &place);
        if (many == 0)
            continue;
        auto &voices = m_voices[now.sound];
        auto voice = std::find_if(voices.begin(), voices.end(), [&](const Voice &any) { return any.number == now.number; });
        if (voice == voices.end()) // A free one: what it had is over.
            voice = std::find_if(voices.begin(), voices.end(), [&](const Voice &any) {
                return std::none_of(all.begin(), all.end(), [&](const Mix::Once &other) { return other.number == any.number; });
            });
        if (voice == voices.end())
            continue;
        voice->number = now.number;
        if (!read(voice->track, place, one, many))
            continue;
        for (int j = 0; j < many; ++j) {
            const float gain = m_mix->gain(now, ahead + j);
            sound[2 * (ahead + j)] += one[2 * j] * gain;
            sound[2 * (ahead + j) + 1] += one[2 * j + 1] * gain;
        }
    }
}

/// Nobody is there any more: the ambience gets darker, as if it came from the next room. A low-pass
/// of the second order at 700 Hz.
void Music::wall(float *ambience, int frames)
{
    static const double w = 2 * M_PI * 700 / rate, alpha = qSin(w) / (2 * 1.06), a0 = 1 + alpha;
    static const double b = (1 - qCos(w)) / 2 / a0, a1 = -2 * qCos(w) / a0, a2 = (1 - alpha) / a0;
    if (m_mix->behindWall(0) == 0 && m_mix->behindWall(frames) == 0) {
        m_wall.fill(0);
        return;
    }
    for (int j = 0; j < frames; ++j) {
        const float behind = m_mix->behindWall(j);
        for (size_t side = 0; side < 2; ++side) {
            float &now = ambience[size_t(j) * 2 + side];
            double &first = m_wall[side * 2], &second = m_wall[side * 2 + 1];
            const double dark = b * double(now) + first;
            first = 2 * b * double(now) - a1 * dark + second;
            second = b * double(now) - a2 * dark;
            now += (float(dark) - now) * behind;
        }
    }
}
