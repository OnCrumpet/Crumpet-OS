#include "picture.h"
#include <QLocale>
#include <QSettings>
#include <mpv/stream_cb.h>

using namespace Qt::StringLiterals;

/// What mpv is to read next, and where it has got to. Its threads use it.
struct Picture::Source {
    std::mutex lock;
    std::shared_ptr<Store> store;
    std::shared_ptr<std::atomic<qint64>> place;
    qint64 begin = 0;
};

namespace {
struct Reader {
    std::shared_ptr<Store> store;
    std::shared_ptr<std::atomic<qint64>> shared;
    qint64 place = 0;
    std::atomic<bool> stop = false;
};

int openStream(void *data, char *, mpv_stream_cb_info *info)
{
    auto *source = static_cast<Picture::Source *>(data);
    const std::lock_guard lock(source->lock);
    if (!source->store)
        return MPV_ERROR_LOADING_FAILED;
    auto *reader = new Reader{source->store, source->place, source->begin};
    info->cookie = reader;
    info->read_fn = [](void *cookie, char *to, uint64_t size) -> int64_t {
        auto *reader = static_cast<Reader *>(cookie);
        const qint64 got = reader->store->read(reader->place, to, qint64(qMin<uint64_t>(size, 1 << 20)), reader->stop);
        *reader->shared = reader->place;
        return got;
    };
    info->cancel_fn = [](void *cookie) {
        auto *reader = static_cast<Reader *>(cookie);
        reader->stop = true;
        reader->store->wake();
    };
    info->close_fn = [](void *cookie) { delete static_cast<Reader *>(cookie); };
    return 0;
}
}

/// The language of the system, in each of the ways that a channel can write it.
static QString ownLanguage()
{
    const auto language = QLocale().language();
    QStringList codes;
    for (const auto kind : {QLocale::ISO639Part1, QLocale::ISO639Part2B, QLocale::ISO639Part2T})
        codes << QLocale::languageToCode(language, kind);
    codes.removeAll(QString());
    return codes.join(u',');
}

Picture::Picture(QQuickItem *parent) : MpvAbstractItem(parent), m_source(std::make_shared<Source>())
{
    mpv_stream_cb_add_ro(mpvController()->mpv(), "live", m_source.get(), openStream);
    for (const auto &[name, value] : std::initializer_list<std::pair<const char *, QVariant>>{
             {"idle", u"yes"_s}, {"keep-open", u"no"_s}, {"terminal", u"no"_s}, {"osc", u"no"_s}, {"osd-level", 0}, {"input-default-bindings", u"no"_s},
             {"ytdl", u"no"_s}, {"load-scripts", u"no"_s}, {"audio-client-name", u"Live TV"_s}, {"hwdec", u"auto-safe"_s}, {"deinterlace", u"auto"_s},
             // It starts with little, and the store keeps the rest, not mpv.
             {"demuxer-lavf-format", u"mpegts"_s}, {"demuxer-lavf-probesize", 1'000'000}, {"demuxer-lavf-analyzeduration", 1}, {"demuxer-max-bytes", 24 << 20},
             {"demuxer-max-back-bytes", 0}, {"demuxer-readahead-secs", 3}, {"cache", u"yes"_s}, {"cache-pause-initial", u"yes"_s}, {"cache-pause-wait", 0.6},
             // Without a sound card the picture still comes.
             {"ao", u"pipewire,pulse,null"_s}, {"sid", u"no"_s}, {"sub-font", u"Inter"_s}, })
        setProperty(QString::fromLatin1(name), value);
    // What television uses, and nothing else: FFmpeg can open hundreds of other kinds, and anybody can send them.
    // The last one is what Linux's pretend tuner sends, which is how a finished image is tried. It is plain samples.
    const QVariantMap known{{u"codec_whitelist"_s, u"mpeg1video,mpeg2video,mpegvideo,mpeg4,h264,hevc,mp2,mp2float,mp3,mp3float,ac3,ac3_fixed,eac3,aac,aac_fixed,aac_latm,s302m"_s}};
    for (const auto &where : {u"demuxer-lavf-o"_s, u"vd-lavc-o"_s, u"ad-lavc-o"_s})
        setProperty(where, known);
    const QSettings settings(u"crumpet-live"_s);
    m_captions = settings.value("captions").toBool();
    m_described = settings.value("described").toBool();
    m_sound = settings.value("sound").toString();
    observeProperty(u"track-list"_s, MPV_FORMAT_NODE);
    observeProperty(u"demuxer-cache-duration"_s, MPV_FORMAT_DOUBLE);
    connect(mpvController(), &MpvController::propertyChanged, this, [this](const QString &name, const QVariant &value) {
        if (name == "track-list"_L1)
            readTracks(value);
        else if (name == "demuxer-cache-duration"_L1)
            m_ahead = value.toDouble();
    }, Qt::QueuedConnection);
    // What mpv says comes a little later, and can still be about the channel before.
    connect(mpvController(), &MpvController::fileStarted, this, [this] {
        m_current = true;
        m_listed = false;
    }, Qt::QueuedConnection);
    // From here on mpv takes what is chosen, and nothing was heard yet.
    connect(mpvController(), &MpvController::fileLoaded, this, [this] {
        m_loaded = m_current;
        prefer();
    }, Qt::QueuedConnection);
    connect(mpvController(), &MpvController::playbackRestart, this, [this] {
        if (!m_seen && m_current) {
            m_seen = true;
            Q_EMIT seenChanged();
            prefer();
        }
    }, Qt::QueuedConnection);
    connect(mpvController(), &MpvController::endFile, this, [this](const QString &why) {
        // "stop" is one that another took the place of.
        if (std::exchange(m_current, false) && (why == "eof"_L1 || why == "error"_L1))
            Q_EMIT ended();
    }, Qt::QueuedConnection);
}

Picture::~Picture()
{
    // mpv ends in a moment, and until then may still want to read.
    const std::lock_guard lock(m_source->lock);
    if (m_source->store)
        m_source->store->close();
}

void Picture::show(const std::shared_ptr<Store> &store, qint64 place, bool captions)
{
    bool other;
    {
        const std::lock_guard lock(m_source->lock);
        other = m_source->store != store;
        m_source->store = store;
        m_source->place = std::make_shared<std::atomic<qint64>>(place);
        m_source->begin = place;
    }
    m_seen = m_current = m_loaded = false;
    m_ahead = 0;
    Q_EMIT seenChanged();
    setProperty(u"pause"_s, false);
    // North America's are hidden in the picture, and nobody can tell before whether there are any.
    setProperty(u"sub-create-cc-track"_s, captions);
    // Numbers of tracks hold within one channel, which is also begun anew when somebody goes back in it.
    if (other) {
        setProperty(u"alang"_s, m_sound.isEmpty() ? ownLanguage() : m_sound + u',' + ownLanguage());
        setProperty(u"aid"_s, u"auto"_s);
        m_sub = 0;
    }
    setProperty(u"sid"_s, u"no"_s);
    m_tries = 0;
    // Another name each time, or mpv takes it for the same.
    command({u"loadfile"_s, u"live://%1"_s.arg(++m_shows)});
}

void Picture::clear()
{
    command({u"stop"_s});
    const std::lock_guard lock(m_source->lock);
    m_source->store.reset();
}

void Picture::letGo(const std::shared_ptr<Store> &store)
{
    // Commands wait there for their turn, and this one stands behind them.
    QMetaObject::invokeMethod(mpvController(), [store] { store->close(); }, Qt::QueuedConnection);
}

void Picture::setPaused(bool is) { setProperty(u"pause"_s, is); }

void Picture::setCovered(bool is)
{
    if (is == m_covered)
        return;
    m_covered = is;
    setProperty(u"sub-visibility"_s, !is);
    Q_EMIT coveredChanged();
}

qint64 Picture::place() const
{
    const std::lock_guard lock(m_source->lock);
    if (!m_source->store)
        return 0;
    const qint64 read = *m_source->place;
    return m_source->store->placeAt(m_source->store->timeAt(read) - qint64(m_ahead * 1000));
}

void Picture::choose(const QString &kind, int id)
{
    const bool audio = kind == "audio"_L1;
    setProperty(audio ? u"aid"_s : u"sid"_s, id ? QVariant(id) : QVariant(u"no"_s));
    QSettings settings(u"crumpet-live"_s);
    if (!audio) {
        m_captions = id != 0;
        m_sub = id;
        settings.setValue("captions", m_captions);
        return;
    }
    for (const QVariant &value : std::as_const(m_tracks)) {
        const QVariantMap one = value.toMap();
        if (one[u"kind"_s] == kind && one[u"id"_s].toInt() == id) {
            m_sound = one[u"code"_s].toString();
            m_described = one[u"described"_s].toBool();
            settings.setValue("sound", m_sound);
            settings.setValue("described", m_described);
        }
    }
}

/// mpv chooses the sound by language. Which is for people who cannot see the picture is known here, and which
/// captions are of a kind that television has. Called for each new list of tracks: only that says whether a
/// choice was taken. It can still be the list of the channel before.
void Picture::prefer()
{
    // A track that FFmpeg cannot open is let go of again, and is not to be tried for ever.
    if (!((m_loaded && m_listed) || m_seen) || m_tries >= 6)
        return;
    const QStringList own = ownLanguage().split(u',');
    int described = 0, best = 0, how = 0;
    bool heard = false, read = false;
    for (const QVariant &value : std::as_const(m_tracks)) {
        const QVariantMap one = value.toMap();
        const int id = one[u"id"_s].toInt();
        const bool chosen = one[u"chosen"_s].toBool();
        if (one[u"kind"_s] == "audio"_L1) {
            if (one[u"described"_s].toBool()) {
                heard |= chosen;
                described = described ? described : id;
            }
            continue;
        }
        if (chosen) {
            read = true;
            m_sub = id;
        }
        if (const int good = id == m_sub ? 3 : own.contains(one[u"code"_s].toString()) ? 2 : 1; good > how) {
            best = id;
            how = good;
        }
    }
    const bool sound = m_described && !heard && described, captions = m_captions && !read && best;
    if (sound)
        setProperty(u"aid"_s, described);
    if (captions)
        setProperty(u"sid"_s, best);
    m_tries += sound || captions;
}

/// As the language calls itself, without the country that Qt adds to some.
static QString nameOf(const QString &code)
{
    const auto language = QLocale::codeToLanguage(code, QLocale::AnyLanguageCode);
    if (language == QLocale::AnyLanguage || language == QLocale::C)
        return {};
    if (language == QLocale::English)
        return u"English"_s;
    if (language == QLocale::Spanish)
        return u"Español"_s;
    const QLocale locale(language);
    const QString name = locale.nativeLanguageName();
    return name.isEmpty() ? QLocale::languageToString(language) : locale.toUpper(name.first(1)) + name.sliced(1);
}

void Picture::readTracks(const QVariant &list)
{
    QVariantList tracks;
    for (const QVariant &value : list.toList()) {
        const QVariantMap one = value.toMap();
        const QString kind = one[u"type"_s].toString();
        if (kind != "audio"_L1 && kind != "sub"_L1)
            continue;
        // The list for FFmpeg does not reach these.
        if (const QString codec = one[u"codec"_s].toString(); kind == "sub"_L1 && codec != "dvb_subtitle"_L1 && codec != "eia_608"_L1)
            continue;
        const QString code = one[u"lang"_s].toString();
        tracks << QVariantMap{{u"id"_s, one[u"id"_s]}, {u"kind"_s, kind}, {u"chosen"_s, one[u"selected"_s]},
            {u"name"_s, nameOf(code)}, {u"code"_s, code},
            {u"described"_s, one[u"visual-impaired"_s]}};
    }
    m_listed = true;
    const bool other = tracks != m_tracks;
    m_tracks = tracks;
    prefer();
    if (other)
        Q_EMIT tracksChanged();
}
