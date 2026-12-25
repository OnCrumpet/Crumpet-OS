#include "clicks.h"
#include <QDebug>
#include <QFile>
#include <QTimer>
#include <opusfile.h>
#include <pulse/glib-mainloop.h>
#include <pulse/pulseaudio.h>

using namespace Qt::StringLiterals;

namespace {
constexpr int rate = 48000; // Opus always gives this.
constexpr int moves = 3;
const QStringList all{u"move-1"_s, u"move-2"_s, u"move-3"_s, u"ok"_s, u"back"_s, u"edge"_s};
QByteArray idOf(const QString &name) { return "crumpet-" + name.toLatin1(); }
}

/// The samples of a file, left and right in turn. Empty when it is missing, damaged, or longer than a small sound is.
QByteArray Clicks::read(const QString &path)
{
    OggOpusFile *file = op_open_file(QFile::encodeName(path).constData(), nullptr);
    if (!file)
        return {};
    QByteArray sound;
    const qint64 length = op_pcm_total(file, -1);
    if (length > 0 && length <= 2 * rate) {
        opus_int16 some[2 * 5760]; // The longest that Opus gives at once.
        int got = 0;
        while ((got = op_read_stereo(file, some, int(std::size(some)))) > 0)
            sound.append(reinterpret_cast<const char *>(some), got * 2 * qsizetype(sizeof *some));
        if (got < 0)
            sound.clear();
    }
    op_free(file);
    return sound;
}

Clicks::Clicks(const QString &folder, QObject *parent)
    : QObject(parent)
{
    for (const QString &name : all) {
        const QByteArray sound = read(folder + u'/' + name + u".ogg"_s);
        if (sound.isEmpty())
            qWarning() << "No sound for" << name << "in" << folder;
        else
            m_sounds.insert(name, sound);
    }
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
            const auto &sounds = static_cast<Clicks *>(self)->m_sounds;
            for (const auto &[name, sound] : sounds.asKeyValueRange()) {
                const pa_sample_spec spec{PA_SAMPLE_S16NE, rate, 2};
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
    // Asked again while it still sounds, "edge" would pile up on itself and get louder: a key held at the
    // end of a row repeats. And one press can ask twice for the same, when a row and its page both do.
    if (const auto last = m_last.constFind(name); last != m_last.cend() && last->elapsed() < (name == "edge"_L1 ? 400 : 30))
        return;
    m_last[name].start();
    // Moving is heard most. Its three notes take turns, so that a long walk doesn't tick like a clock.
    const QString sound = name == "move"_L1 ? u"move-%1"_s.arg(m_moves = m_moves % moves + 1) : name;
    if (!m_sounds.contains(sound) || pa_context_get_state(m_context) != PA_CONTEXT_READY)
        return;
    if (auto *asked = pa_context_play_sample(m_context, idOf(sound).constData(), nullptr, PA_VOLUME_NORM, nullptr, nullptr))
        pa_operation_unref(asked);
}
