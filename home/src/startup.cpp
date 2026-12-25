#include "startup.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <opusfile.h>
#include <pulse/pulseaudio.h>

using namespace Qt::StringLiterals;

namespace {
constexpr pa_sample_spec spec{PA_SAMPLE_S16NE, Once::rate, 2};

/// The whole file, or nothing if it is damaged or no short sound.
std::vector<qint16> readAll(const QString &path)
{
    const std::unique_ptr<OggOpusFile, void (*)(OggOpusFile *)> file{op_open_file(QFile::encodeName(path).constData(), nullptr), op_free};
    const qint64 length = file ? op_pcm_total(file.get(), -1) : 0;
    if (length <= 0 || length > 15 * Once::rate)
        return {};
    std::vector<qint16> sound(size_t(length) * 2);
    for (size_t have = 0; have < sound.size();) {
        const int got = op_read_stereo(file.get(), sound.data() + have, int(sound.size() - have));
        if (got <= 0)
            return {};
        have += size_t(got) * 2;
    }
    return sound;
}

/// Writes down that this start of the device had its sound. False if it had it already, or if that
/// can't be written, as on a full disk. In a file of its own: the settings can be locked by another
/// program, and the home screen would wait for that before it draws anything. Not in
/// XDG_RUNTIME_DIR, which goes when one signs out. After a full disk, the first start of this program
/// with room again has the sound, even if the device has been on for long.
bool firstTime(const QByteArray &boot)
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/crumpet-home/startup-heard"_s;
    if (QFile last(path); last.open(QFile::ReadOnly) && last.readAll() == boot)
        return false;
    QSaveFile now(path);
    return QDir().mkpath(QFileInfo(path).path()) && now.open(QFile::WriteOnly) && now.write(boot) == boot.size() && now.commit();
}
}

bool Once::give(qint16 *to, int frames)
{
    for (int i = 0; i < frames; ++i) {
        // Nobody has heard anything yet, so there is nothing to fade.
        if (m_leaves && m_at < before)
            m_at = length();
        const bool ended = m_at >= length() || m_faded >= fade;
        const float left = m_leaves && !ended ? 1 - float(m_faded++) / fade : 1;
        for (int side = 0; side < 2; ++side)
            *to++ = ended || m_at < before ? 0 : qint16(float(m_sound[size_t(m_at - before) * 2 + size_t(side)]) * left * left);
        if (!ended)
            ++m_at;
    }
    return m_at < length() && m_faded < fade;
}

QByteArray Startup::thisBoot()
{
    QFile file(u"/proc/sys/kernel/random/boot_id"_s);
    return file.open(QFile::ReadOnly) ? file.readAll().trimmed() : QByteArray();
}

Startup::Startup(const QString &file, const QByteArray &boot, std::chrono::milliseconds patience, QObject *parent)
    : QObject(parent)
    , m_settings(u"crumpet-home"_s, u"settings"_s)
{
    auto sound = readAll(file);
    m_able = !sound.empty();
    if (!m_able)
        qWarning() << "No sound when it starts:" << file << "is missing or damaged";
    m_patience.setSingleShot(true);
    connect(&m_patience, &QTimer::timeout, this, &Startup::over);
    // Written down before it is played: if this program stops and starts again and again, nobody has
    // to hear it each time. Also when it is off, so that turning it on is for the next start.
    if (boot.isEmpty() || !firstTime(boot) || !m_able || !on())
        return;
    m_once = std::make_unique<Once>(std::move(sound));
    m_state = Waits;
    m_tooLate.setRemainingTime(patience);
    m_patience.start(patience);
}

Startup::~Startup()
{
    letGo();
}

void Startup::setOn(bool on)
{
    m_settings.setValue(u"startup-sound"_s, on);
    if (!on && m_state == Plays)
        m_once->leave();
    else if (!on)
        over();
    Q_EMIT changed();
}

void Startup::setFits(bool fits)
{
    if (fits == m_fits)
        return;
    m_fits = fits;
    if (m_state == Waits && fits)
        play();
    else if (m_state == Plays && !fits)
        leave();
    Q_EMIT changed();
}

/// The moment is over while it plays. If only the silence was given so far, it may still come: a TV
/// that wakes up can lose its sound output for a moment.
void Startup::leave()
{
    if (m_loop)
        pa_threaded_mainloop_lock(m_loop);
    const bool begun = m_once->begun();
    m_once->leave();
    if (m_loop)
        pa_threaded_mainloop_unlock(m_loop);
    if (begun || !on())
        return;
    letGo();
    ++m_try;
    m_once->rewind();
    m_state = Waits;
    m_patience.start(int(m_tooLate.remainingTime()));
}

void Startup::play()
{
    m_state = Plays;
    // Whatever becomes of the sound server, the music does not wait for ever.
    m_patience.start(std::chrono::milliseconds(m_once->length() * 1000LL / Once::rate + 5000));
    openLoop();
}

void Startup::openLoop()
{
    // A thread of its own, so that a home screen that is still busy starting does not make it stutter.
    m_loop = pa_threaded_mainloop_new();
    m_context = pa_context_new(pa_threaded_mainloop_get_api(m_loop), "crumpet-home-startup");
    pa_context_set_state_callback(m_context, [](pa_context *context, void *self) {
        auto *startup = static_cast<Startup *>(self);
        const auto state = pa_context_get_state(context);
        if (state == PA_CONTEXT_READY)
            startup->openStream();
        else if (state == PA_CONTEXT_FAILED || state == PA_CONTEXT_TERMINATED)
            startup->ends();
    }, this);
    pa_threaded_mainloop_start(m_loop);
    pa_threaded_mainloop_lock(m_loop);
    if (pa_context_connect(m_context, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr) < 0)
        ends();
    pa_threaded_mainloop_unlock(m_loop);
}

/// In the sound's own thread, like all that it asks for.
void Startup::openStream()
{
    auto *about = pa_proplist_new();
    pa_proplist_sets(about, PA_PROP_MEDIA_ROLE, "event");
    m_stream = pa_stream_new_with_proplist(m_context, "Start of the device", &spec, nullptr, about);
    pa_proplist_free(about);
    if (!m_stream) {
        ends();
        return;
    }
    pa_stream_set_state_callback(m_stream, [](pa_stream *stream, void *self) {
        const auto state = pa_stream_get_state(stream);
        if (state == PA_STREAM_FAILED || state == PA_STREAM_TERMINATED)
            static_cast<Startup *>(self)->ends();
    }, this);
    pa_stream_set_write_callback(m_stream, [](pa_stream *stream, size_t bytes, void *self) {
        auto *startup = static_cast<Startup *>(self);
        if (startup->m_drains)
            return;
        std::vector<qint16> sound(bytes / sizeof(qint16));
        const bool more = startup->m_once->give(sound.data(), int(sound.size() / 2));
        pa_stream_write(stream, sound.data(), sound.size() * sizeof(qint16), nullptr, 0, PA_SEEK_RELATIVE);
        if (more)
            return;
        // Not over yet: the last of it is still on its way to the loudspeakers.
        startup->m_drains = true;
        const auto ended = [](pa_stream *, int, void *self) { static_cast<Startup *>(self)->ends(); };
        if (auto *asked = pa_stream_drain(stream, ended, self))
            pa_operation_unref(asked);
    }, this);
    // A fifth of a second, as for the music: enough not to stutter, and little enough to stop when it should.
    constexpr uint32_t any = uint32_t(-1);
    const pa_buffer_attr buffer{any, uint32_t(pa_usec_to_bytes(200000, &spec)), any, any, any};
    pa_stream_connect_playback(m_stream, nullptr, &buffer, PA_STREAM_ADJUST_LATENCY, nullptr, nullptr);
}

/// From the sound's own thread. What is said of an earlier try, before it waited again, counts no more.
void Startup::ends()
{
    QMetaObject::invokeMethod(this, [this, which = m_try] {
        if (which == m_try)
            over();
    }, Qt::QueuedConnection);
}

void Startup::over()
{
    if (m_state == Over)
        return;
    m_state = Over;
    m_patience.stop();
    letGo();
    m_once.reset();
    Q_EMIT changed();
}

void Startup::letGo()
{
    if (!m_loop)
        return;
    pa_threaded_mainloop_stop(m_loop);
    if (m_stream) {
        pa_stream_set_state_callback(m_stream, nullptr, nullptr);
        pa_stream_unref(m_stream);
        m_stream = nullptr;
    }
    pa_context_set_state_callback(m_context, nullptr, nullptr);
    pa_context_disconnect(m_context);
    pa_context_unref(m_context);
    m_context = nullptr;
    pa_threaded_mainloop_free(m_loop);
    m_loop = nullptr;
    m_drains = false;
}
