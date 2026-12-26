#include "player.h"
#include "cell.h"
#include "stage.h"
#include <QSettings>
#include <QStandardPaths>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QRegularExpression>
#include <cmath>
#include <QFile>
#include <QProcessEnvironment>
#include <csignal>
#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

// The live screen of a computer comes as WebRTC, which mpv does not know. GStreamer unpacks it. The
// sound goes over silence, or a computer that sends none would leave the picture waiting for it.
// The player is the one that everything in there ends with, also while nothing has come yet.
// Both are in one house, so no server out on the web is asked for the way (the empty stun-server).
static const auto fromScreen = uR"(mkfifo /tmp/screen
gst-launch-1.0 -q whepclientsrc name=s 'stun-server=""' "signaller::whep-endpoint=$1" 'video-codecs=<VP8>' \
  matroskamux name=m streamable=true ! fdsink fd=1 \
  audiotestsrc is-live=true wave=silence ! audio/x-raw,rate=48000,channels=2 ! audiomixer name=a force-live=true ignore-inactive-pads=true \
  ! audio/x-raw,channels=2 ! opusenc ! queue ! m. \
  s.video_0 ! video/x-vp8 ! queue ! m. \
  s.audio_0 ! audio/x-raw ! audioconvert ! audioresample ! queue ! a. > /tmp/screen &
shift
exec "$@" < /tmp/screen)"_s;

// Where the player's own sound service listens (session/sound.conf).
static const auto soundFolder = u"/crumpet-cast-sound"_s;

/// How the words look, as chosen in the home screen's settings (home/src/device.h).
static QStringList looks()
{
    const QSettings home(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-home/settings.conf"_s, QSettings::IniFormat);
    return {u"--osd-font-size=%1"_s.arg(qRound(30 * std::clamp(home.value("size", 1.0).toDouble(), 0.8, 1.6))),
        // Files' player has a dark ground behind its words too. Without it they are lost over a bright film.
        home.value("contrast", false).toBool() ? u"--osd-back-color=#FF000000"_s : u"--osd-back-color=#C00B0D12"_s};
}

QStringList Player::command(const Item &item, const QString &keys, const QString &screen)
{
    const QString run = qEnvironmentVariable("XDG_RUNTIME_DIR");
    QStringList line{u"bwrap"_s, u"--unshare-all"_s, u"--share-net"_s, u"--die-with-parent"_s, u"--new-session"_s, u"--clearenv"_s,
        u"--ro-bind"_s, u"/usr"_s, u"/usr"_s, u"--symlink"_s, u"usr/bin"_s, u"/bin"_s, u"--symlink"_s, u"usr/lib"_s, u"/lib"_s,
        u"--symlink"_s, u"usr/lib"_s, u"/lib64"_s, u"--ro-bind"_s, u"/sys"_s, u"/sys"_s, u"--proc"_s, u"/proc"_s, u"--dev"_s, u"/dev"_s,
        u"--tmpfs"_s, u"/tmp"_s, u"--ro-bind"_s, keys, u"/tmp/keys.conf"_s, u"--dir"_s, u"/run/user"_s};
    // Names on the network, certificates and fonts. Nothing else in /etc is for it to know.
    for (const auto *known : {"/etc/resolv.conf", "/etc/hosts", "/etc/nsswitch.conf", "/etc/ssl", "/etc/ca-certificates", "/etc/fonts", "/etc/ld.so.cache", "/etc/vulkan", "/etc/egl"})
        line << u"--ro-bind-try"_s << QLatin1StringView(known) << QLatin1StringView(known);
    // The list of the fonts, which this program needs too and so has made by now. Without it the player reads
    // every font at each start before it can write "Loading", and its window stays black meanwhile.
    line << u"--ro-bind-try"_s << QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/fontconfig"_s << u"/tmp/.cache/fontconfig"_s;
    // The graphics card, which decodes and draws.
    for (const auto *card : {"/dev/dri", "/dev/nvidia0", "/dev/nvidiactl", "/dev/nvidia-modeset", "/dev/nvidia-uvm"})
        line << u"--dev-bind-try"_s << QLatin1StringView(card) << QLatin1StringView(card);
    line << u"--ro-bind"_s << screen << u"/run/user/wayland-0"_s << u"--ro-bind-try"_s << run + soundFolder << u"/run/user/sound"_s;
    for (const auto &[name, value] : {std::pair{u"PATH"_s, u"/usr/bin"_s}, {u"HOME"_s, u"/tmp"_s}, {u"XDG_RUNTIME_DIR"_s, u"/run/user"_s},
                                      {u"WAYLAND_DISPLAY"_s, u"wayland-0"_s}, {u"PULSE_SERVER"_s, u"unix:/run/user/sound/native"_s}, {u"LANG"_s, u"C.UTF-8"_s}})
        line << u"--setenv"_s << name << value;
    line << u"--"_s;

    QStringList mpv{u"mpv"_s, u"--no-config"_s, u"--load-scripts=no"_s, u"--ytdl=no"_s, u"--osc=no"_s, u"--load-console=no"_s, u"--load-stats-overlay=no"_s,
        u"--load-select=no"_s, u"--load-positioning=no"_s, u"--load-commands=no"_s, u"--load-context-menu=no"_s,
        u"--input-default-bindings=no"_s, u"--input-conf=/tmp/keys.conf"_s, u"--input-ipc-client=fd://3"_s, u"--input-media-keys=no"_s, u"--input-terminal=no"_s,
        u"--input-ar-delay=500"_s, // An unhurried press of Left is still one press.
        u"--msg-level=all=warn"_s,
        u"--fullscreen=no"_s, u"--border=no"_s, u"--window-maximized=yes"_s, u"--force-window=immediate"_s, u"--osd-msg1=$>"_s + Stage::tr("Loading…"), u"--background-color=#000000"_s,
        u"--wayland-app-id=io.github.oncrumpet.cast"_s, u"--title=$>"_s + Stage::tr("Cast to this TV"), u"--stop-screensaver=always"_s, u"--cursor-autohide=always"_s,
        u"--gpu-context=waylandvk,wayland"_s, u"--hwdec=auto-safe"_s, u"--ao=pulse,null"_s, u"--image-display-duration=inf"_s, u"--osd-font=Inter"_s,
        u"--osd-border-style=background-box"_s, u"--osd-shadow-offset=8"_s, u"--osd-margin-x=40"_s, u"--osd-margin-y=34"_s,
        u"--autoload-files=no"_s, u"--network-timeout=20"_s, u"--volume-max=100"_s,
        // What it keeps of the film behind this place is always the same amount, which asked() counts on.
        u"--demuxer-max-back-bytes=50MiB"_s, u"--demuxer-donate-buffer=no"_s,
        // A list of parts may name more of them on the web, and nothing on the device. So it does not
        // matter how they are called, and many real ones have odd names.
        u"--demuxer-lavf-o=protocol_whitelist=[http,https,tcp,tls,crypto,data,httpproxy],extension_picky=0,allowed_extensions=ALL,allowed_segment_extensions=ALL"_s};
    mpv += looks();
    if (!rules::isScreen(item))
        return line + mpv + QStringList{u"--idle=yes"_s};
    QString where = item.url.toString(QUrl::FullyEncoded);
    // gst-launch reads its line as a language. An address needs none of what means something there.
    for (const QChar c : u"!\"'\\;,(){}[]$`"_s)
        where.replace(c, QString::fromLatin1(QUrl::toPercentEncoding(c)));
    // Live: shown as it comes, rather than smoothly and late.
    return line + QStringList{u"sh"_s, u"-c"_s, fromScreen, u"sh"_s, where} + mpv
        + QStringList{u"--idle=no"_s, u"--profile=low-latency"_s, u"--audio-buffer=0.1"_s, u"--cache=no"_s, u"--demuxer-lavf-format=matroska"_s, u"-"_s};
}

Player::Player(const QString &keys, const QString &sound, QObject *parent)
    : QObject(parent)
    , m_keys(keys)
    , m_sound(sound)
{
    m_lingers.setSingleShot(true);
    m_lingers.setInterval(3s);
    connect(&m_lingers, &QTimer::timeout, this, &Player::close);
    // A computer that offers its screen and then sends nothing.
    m_starts.setObjectName("starts"); // for the test
    m_starts.setParent(this);
    m_starts.setSingleShot(true);
    connect(&m_starts, &QTimer::timeout, this, [this] {
        qWarning("Nothing could be seen after %lld seconds", (long long)m_starts.interval() / 1000);
        close();
        Q_EMIT failed();
    });
}

Player::~Player()
{
    close();
    if (m_sounds) {
        m_sounds->kill();
        m_sounds->waitForFinished(1000);
    }
}

void Player::set(State state)
{
    m_state = state;
    if (state != Loading)
        m_starts.stop();
    Q_EMIT changed();
}

void Player::play(const Item &item)
{
    m_lingers.stop();
    m_item = item;
    m_came.clear();
    m_format.clear();
    m_lasts = false;
    m_at = item.start;
    m_length = 0;
    m_speed = item.speed;
    m_hurries = m_paused = false;
    if (item.volume >= 0)
        m_volume = item.volume;
    if (m_open && (m_screen || rules::isScreen(item)))
        close();
    if (!m_open) {
        m_screen = rules::isScreen(item);
        m_open = begin(item);
        if (!m_open) {
            QMetaObject::invokeMethod(this, &Player::failed, Qt::QueuedConnection);
            return;
        }
        int id = 0;
        for (const auto *what : {"time-pos", "duration", "pause", "volume", "mute", "seekable"})
            say({u"observe_property"_s, ++id, QLatin1StringView(what)});
        say({u"set_property"_s, u"volume"_s, m_volume * 100});
        say({u"set_property"_s, u"mute"_s, m_muted});
    }
    // mpv itself gives up on a server that says nothing for 20 seconds. A slow device may need longer
    // than a computer's screen should take until the first picture is there.
    m_starts.start(m_screen ? 40s : 180s);
    if (!m_screen)
        load(item);
    // It can take a while, and a black screen looks as if nothing had come.
    // Last, because load() still speaks for the film before, which may be paused.
    say({u"set_property"_s, u"osd-msg1"_s, u"$>"_s + Stage::tr("Loading…")});
    set(Loading);
}

/// Starts the sound service that the player gets. Without it the film is silent.
bool Player::openSound()
{
    if (m_sounds && m_sounds->state() != QProcess::NotRunning)
        return true;
    const QString folder = qEnvironmentVariable("XDG_RUNTIME_DIR") + soundFolder, socket = folder + u"/native"_s;
    // Only this person may go in, as in the folder it is in.
    if (::mkdir(QFile::encodeName(folder), 0700) && errno != EEXIST)
        return false;
    QFile::remove(socket);
    delete m_sounds;
    m_sounds = new QProcess(this);
    m_sounds->setProcessChannelMode(QProcess::ForwardedChannels);
    auto with = QProcessEnvironment::systemEnvironment();
    with.insert(u"PULSE_RUNTIME_PATH"_s, folder);
    m_sounds->setProcessEnvironment(with);
    m_sounds->setChildProcessModifier([] { ::prctl(PR_SET_PDEATHSIG, SIGKILL); });
    m_sounds->start(u"pipewire-pulse"_s, {u"-c"_s, m_sound});
    // It takes some hundredths of a second, once each time this program runs.
    for (int i = 0; i < 100 && !QFile::exists(socket); ++i)
        if (m_sounds->waitForFinished(10) || m_sounds->state() == QProcess::NotRunning)
            return false;
    return QFile::exists(socket);
}

bool Player::begin(const Item &item)
{
    if (!openSound())
        qWarning("There is no sound");
    int ends[2];
    m_cell = new Cell(this);
    // Without its own way to the screen it could press keys for whoever broke into it.
    if (m_cell->place().isEmpty() || ::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends)) {
        qWarning("There is no safe way to show it");
        delete std::exchange(m_cell, nullptr);
        return false;
    }
    m_line = new QLocalSocket(this);
    m_line->setSocketDescriptor(ends[0]);
    connect(m_line, &QLocalSocket::readyRead, this, [this] {
        while (m_line && m_line->canReadLine())
            hear(QJsonDocument::fromJson(m_line->readLine()).object());
    });
    m_process = new QProcess(this);
    // What went wrong goes to the journal.
    m_process->setProcessChannelMode(QProcess::ForwardedChannels);
    m_process->setStandardInputFile(QProcess::nullDevice());
    m_process->setChildProcessModifier([end = ends[1]] {
        if (end == 3)
            ::fcntl(3, F_SETFD, 0);
        else
            ::dup2(end, 3);
    });
    connect(m_process, &QProcess::finished, this, &Player::ended);
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            ended(-1);
    });
    QStringList line = command(item, m_keys, m_cell->place());
    const QString program = line.takeFirst();
    m_process->start(program, line);
    ::close(ends[1]);
    return true;
}

void Player::load(const Item &item)
{
    m_loaded = false;
    m_sinceKey.invalidate();
    // A part of the film before says nothing about this one.
    mark(-1, -1);
    say({u"set_property"_s, u"pause"_s, false});
    say({u"set_property"_s, u"speed"_s, item.speed});
    say({u"set_property"_s, u"volume"_s, m_volume * 100});
    say({u"set_property"_s, u"http-header-fields"_s, QJsonArray::fromStringList(item.headers)});
    // The home screen shows it for the open window.
    say({u"set_property"_s, u"title"_s, u"$>"_s + (item.title.isEmpty() ? Stage::tr("Cast to this TV") : item.title)});
    QString what = item.url.toString(QUrl::FullyEncoded);
    if (!item.content.isEmpty())
        what = u"hex://"_s + QString::fromLatin1(item.content.toHex());
    QJsonObject how{{u"start"_s, QString::number(item.start, 'f', 3)}};
    // Without an address mpv takes it for a list of songs, and plays each part as a film of its own.
    if (!item.content.isEmpty() && item.mime.contains("mpegurl"_L1, Qt::CaseInsensitive)) {
        how[u"demuxer"_s] = u"+lavf"_s;
        how[u"demuxer-lavf-format"_s] = u"hls"_s;
    }
    // A number of its own, so that the end of the one before is not taken for the end of this one.
    say({u"loadfile"_s, what, u"replace"_s, -1, how});
}

void Player::say(const QJsonArray &what)
{
    if (m_line)
        m_line->write(QJsonDocument(QJsonObject{{u"command"_s, what}}).toJson(QJsonDocument::Compact) + '\n');
}

void Player::hear(const QJsonObject &said)
{
    const QString event = said[u"event"].toString();
    if (event == "property-change"_L1) {
        const QString name = said[u"name"].toString();
        const QJsonValue now = said[u"data"];
        if (name == "time-pos"_L1 && now.isDouble() && m_loaded) {
            m_at = std::max(0.0, now.toDouble());
            // Someone moved on past the part: mpv does not go back to it from there.
            m_inPart |= m_at <= m_to;
            if (m_inPart && m_at > m_to + 2) {
                mark(-1, -1);
                note(Stage::tr("Nothing is repeated any more."), 3000);
            }
        } else if (name == "seekable"_L1)
            m_seekable = now.toBool(true);
        else if (name == "duration"_L1 && m_loaded)
            m_length = now.toDouble();
        else if (name == "volume"_L1 && now.isDouble())
            m_volume = std::clamp(now.toDouble() / 100, 0.0, 1.0);
        else if (name == "mute"_L1)
            m_muted = now.toBool();
        else if (name == "pause"_L1) {
            // Also while it still loads.
            m_paused = now.toBool();
            if (m_state == Playing || m_state == Paused) {
                set(m_paused ? Paused : Playing);
                speak();
                sayPart(); // It stood there while the film was paused.
                return;
            }
        }
        else
            return;
        if (m_screen)
            catchUp();
        Q_EMIT changed();
    } else if (said.contains(u"request_id") && said[u"data"].toObject().contains(u"seekable-ranges")) {
        asked(said[u"data"].toObject());
    } else if (said.contains(u"request_id") && said[u"data"].toObject().contains(u"samplerate")) {
        if (m_state == Playing || m_state == Paused)
            m_format = said[u"data"][u"format"].toString();
    } else if (said.contains(u"request_id") && said[u"data"].toObject().contains(u"codec")) {
        if (m_state != Playing && m_state != Paused)
            return; // About the song before.
        const QJsonObject sound = said[u"data"].toObject();
        const double rate = sound[u"demux-samplerate"].toDouble();
        // mpv's names for the rest are not what people call them.
        static const QHash<QString, QString> names{{u"flac"_s, u"FLAC"_s}, {u"alac"_s, u"ALAC"_s}, {u"mp3"_s, u"MP3"_s}, {u"aac"_s, u"AAC"_s}, {u"opus"_s, u"Opus"_s}, {u"vorbis"_s, u"Vorbis"_s}};
        const QString codec = sound[u"codec"].toString(), name = codec.startsWith("pcm_s"_L1) || codec.startsWith("pcm_f"_L1) ? u"PCM"_s : names.value(codec);
        // Of a radio station mpv takes what it has loaded for the length, and that grows and grows.
        // Of WebM it does not say this number, but there one can move to any place.
        m_lasts = sound[u"demux-duration"].toDouble() > 0 || m_seekable;
        m_came.clear();
        QString came = u"%1, %2 kHz"_s.arg(name, QLocale().toString(rate / 1000, 'g', 6));
        // PCM says it in its name. Of what was packed without loss mpv only tells whether it needs more than
        // 16 bits, and then it is 24: files with any other number are hardly ever made. For the rest it
        // means nothing.
        static const QRegularExpression number(u"^pcm_[sf](\\d+)"_s);
        const QString bits = name == "PCM"_L1 ? number.match(codec).captured(1) : name != "FLAC"_L1 && name != "ALAC"_L1 ? QString()
            : m_format.startsWith("s16"_L1) ? u"16"_s : m_format.startsWith("s32"_L1) ? u"24"_s : QString();
        if (!bits.isEmpty())
            came += u", "_s + Stage::tr("%1 bit").arg(QLocale().toString(bits.toInt()));
        if (rate > 0 && !name.isEmpty())
            m_came = Stage::tr("Sent as %1").arg(came);
        speak();
    } else if (event == "start-file"_L1) {
        // What was said before was about the one before.
        m_loaded = true;
    } else if (event == "playback-restart"_L1 && m_state == Loading && (m_loaded || m_screen)) {
        // Before "start-file" it is the one before that began, just as the next was sent.
        // Now it can be seen.
        speak();
        if (!m_screen && !rules::isSound(m_item) && !rules::isPicture(m_item) && !m_item.title.isEmpty())
            say({u"expand-properties"_s, u"show-text"_s, u"$>"_s + m_item.title, 4000});
        // Asked each time: watching it says nothing about a song that came the same way as the one before.
        if (rules::isSound(m_item)) {
            say({u"get_property"_s, u"audio-params"_s});
            say({u"get_property"_s, u"current-tracks/audio"_s});
        }
        set(m_paused ? Paused : Playing);
    } else if (event == "client-message"_L1) {
        // OK on the remote (session/keys.conf). Pressed again while nothing is there to see yet, it is
        // meant to hurry the film, and must not have it start as a still picture.
        if (m_state == Playing || m_state == Paused)
            press(said[u"args"].toArray().at(0).toString());
    } else if (event == "end-file"_L1) {
        const QString why = said[u"reason"].toString();
        // "stop" is what we asked for, "redirect" a list that leads to the film. Before it began, it is
        // the end of the one before.
        if (!m_loaded)
            return;
        if (why == "error"_L1 || (why == "eof"_L1 && m_state == Loading)) {
            rest();
            Q_EMIT failed();
        } else if (why == "eof"_L1) {
            rest();
            Q_EMIT finished();
        }
    }
}

/// Said first: on a slow device the picture takes a moment to follow.
void Player::move(const QString &key, double by, const QString &text)
{
    // A key held down comes many times a second, faster than a slow device finds the places.
    const qint64 since = m_sinceKey.isValid() ? m_sinceKey.elapsed() : 1000;
    if (key == m_lastKey && since < 150)
        return;
    m_lastKey = key;
    m_sinceKey.start();
    // From where the press before leads to, if it surely leads there, and never so far that the film ends by it.
    const double from = since < 1000 && m_seekable ? m_goal : m_at;
    m_goal = std::max(0.0, from + by);
    if (by > 0 && m_length > 0)
        m_goal = std::max(from, std::min(m_goal, m_length - 3));
    // Who goes back is often after one part. With a song it stands there already.
    const bool teach = by < 0 && !m_knowsUp && !rules::isSound(m_item);
    if (m_seekable)
        note(teach ? text + u'\n' + Stage::tr("Up repeats a part.") : text, teach ? 4000 : 2000);
    say({u"osd-bar"_s, u"seek"_s, m_goal, u"absolute+exact"_s});
    // Nobody knows whether it moved: mpv only does within what it has loaded. So just show where it is.
    if (!m_seekable)
        say({u"show-progress"_s});
}

/// What the keys of the remote mean (session/keys.conf).
void Player::press(const QString &key)
{
    if (key == QLatin1StringView(okWord)) {
        say({u"cycle"_s, u"pause"_s});
        // When it pauses, words() says more than this would, and the bar comes alone.
        m_state == Playing ? say({u"osd-bar"_s, u"show-progress"_s}) : say({u"show-progress"_s});
    } else if (!canSeek()) {
        return;
    } else if (key == QLatin1StringView(backWord)) {
        move(key, -10, Stage::tr("10 seconds back"));
    } else if (key == QLatin1StringView(onWord)) {
        move(key, 10, Stage::tr("10 seconds on"));
    } else if (key == QLatin1StringView(farBackWord)) {
        move(key, -30, Stage::tr("30 seconds back"));
    } else if (key == QLatin1StringView(farOnWord)) {
        move(key, 30, Stage::tr("30 seconds on"));
    } else if (key == QLatin1StringView(repeatWord)) {
        m_knowsUp = true;
        if (m_from < 0) {
            mark(m_at, -1);
            sayPart();
        } else if (m_to < 0 && m_at > m_from + 1) {
            // A sender that cannot send the beginning again: mpv has to have it still, or it would stand still at
            // the end and then end the film. asked() goes on.
            m_until = m_at;
            m_seekable ? repeat() : say({u"get_property"_s, u"demuxer-cache-state"_s});
        } else if (m_to < 0) {
            mark(-1, -1);
            note(Stage::tr("That part is too short. Press Up where it should begin."), 5000);
        } else {
            mark(-1, -1);
            note(Stage::tr("Nothing is repeated any more."), 3000);
        }
    }
}

void Player::repeat()
{
    mark(m_from, m_until);
    // mpv is already a little past the end, and from there it would just play on.
    m_sinceKey.invalidate(); // The next arrow counts from there.
    say({u"seek"_s, m_from, u"absolute+exact"_s});
    sayPart();
}

/// What mpv still has of a film that can only be sent from start to end.
void Player::asked(const QJsonObject &kept)
{
    const double until = std::exchange(m_until, -1);
    if (until < 0 || m_from < 0 || m_to >= 0)
        return; // Someone pressed something else meanwhile.
    // It keeps up to 50 MB of what was shown, and throws away the oldest first, some seconds at once. So a
    // part that takes clearly less than that is still there the next time. 10 seconds are for what it
    // needs from before the part.
    const double shown = kept[u"total-bytes"].toDouble() - kept[u"fw-bytes"].toDouble(), most = 45. * 1024 * 1024;
    for (const QJsonValue &one : kept[u"seekable-ranges"].toArray()) {
        // It ends with the last piece that is whole, which can be a little before this place.
        const double first = one[u"start"].toDouble(), last = one[u"end"].toDouble();
        if (first <= m_from && last >= m_from && std::min(1., (until - m_from + 10) / (until - first)) * shown <= most) {
            m_until = until;
            return repeat();
        }
    }
    mark(-1, -1);
    note(Stage::tr("That part is too long to repeat. Choose a shorter one."), 5000);
}

/// What stands on the screen as long as nothing else does.
QString Player::words() const
{
    // "$>" says that what follows is a name, and nothing for mpv to work out.
    QStringList about;
    if (rules::isSound(m_item)) {
        // For those who care how it sounds: what the sender really sent, which can be less than what it has.
        if (!m_item.title.isEmpty())
            about += m_item.title;
        if (!m_came.isEmpty())
            about += m_came;
    }
    const QString song = about.isEmpty() ? QString() : u"$>"_s + about.join(u'\n');
    // A single photo stands still anyway, and the word would only be in its way.
    if (rules::isPicture(m_item) && m_item.showFor <= 0)
        return song;
    const QString time = !canSeek() ? QString() : rules::isSound(m_item) && !m_lasts ? u"${time-pos}"_s : u"${time-pos}${?duration: / ${duration}}"_s;
    // A song has no picture that would show that it goes on.
    if (!m_paused) {
        if (!rules::isSound(m_item))
            return song;
        // Nor is there one that this would be in the way of. Radio has nothing to go back to.
        const QString again = m_from >= 0 ? part() : m_lasts ? Stage::tr("Up repeats a part.") : QString();
        return time + (again.isEmpty() ? again : u'\n' + again) + (song.isEmpty() ? song : u'\n' + song);
    }
    QString all = Stage::tr("Paused");
    if (canSeek())
        all += u"  "_s + time + u'\n'
            + (m_from < 0 ? Stage::tr("OK goes on. Left and right move ten seconds. Up repeats a part.")
                          : part() + u'\n' + Stage::tr("OK goes on. Left and right move ten seconds."));
    return song.isEmpty() ? all : all + u'\n' + song;
}

QString Player::part() const
{
    return m_from < 0 ? QString() : m_to < 0 ? Stage::tr("The part to repeat begins here. Press Up again where it ends.") : Stage::tr("This part is repeated now. Up ends that.");
}

/// The words that stay. mpv only takes new ones up when something else happens, and while the film is paused
/// that can be never (seen with 0.42). A note makes it look at once, also an empty one.
void Player::speak()
{
    say({u"set_property"_s, u"osd-msg1"_s, words()});
    if (m_paused)
        note({}, 1);
}

/// While the film is paused, and with a song always, words() says it for as long as that lasts.
void Player::sayPart()
{
    if (m_state == Playing && m_from >= 0 && !rules::isSound(m_item))
        note(part(), 5000);
}

/// The part to repeat. Less than nothing means that no place was chosen.
void Player::mark(double from, double to)
{
    m_from = from;
    m_to = to;
    m_until = -1;
    m_inPart = false; // What mpv said until now may be from a little behind the end.
    say({u"set_property"_s, u"ab-loop-a"_s, from < 0 ? QJsonValue(u"no"_s) : QJsonValue(from)});
    say({u"set_property"_s, u"ab-loop-b"_s, to < 0 ? QJsonValue(u"no"_s) : QJsonValue(to)});
    if (m_state == Paused || (m_state == Playing && rules::isSound(m_item)))
        say({u"set_property"_s, u"osd-msg1"_s, words()});
    // What was said about the key before may no longer be true, also when the next film was sent.
    note({}, 1);
}

bool Player::canSeek() const { return !m_screen && !rules::isPicture(m_item); }

void Player::note(const QString &text, int milliseconds) { say({u"show-text"_s, text, milliseconds}); }

/// What came while the window opened, or while it was paused, would keep a live screen late for good.
void Player::catchUp()
{
    const double late = m_length - m_at;
    const bool hurry = late > (m_hurries ? 0.25 : 0.7);
    if (m_state != Playing || hurry == m_hurries)
        return;
    m_hurries = hurry;
    say({u"set_property"_s, u"speed"_s, hurry ? 1.5 : 1.0});
}

void Player::pause(bool on) { say({u"set_property"_s, u"pause"_s, on}); }
void Player::seek(double to)
{
    m_sinceKey.invalidate(); // The next arrow counts from here.
    say({u"seek"_s, std::max(0.0, to), u"absolute"_s});
}
void Player::setSpeed(double speed)
{
    // What is live has only one.
    if (m_screen)
        return;
    m_speed = std::clamp(speed, 0.25, 4.0);
    say({u"set_property"_s, u"speed"_s, m_speed});
}

void Player::setVolume(double volume)
{
    m_volume = std::clamp(volume, 0.0, 1.0);
    say({u"set_property"_s, u"volume"_s, m_volume * 100});
    Q_EMIT changed();
}

void Player::setMuted(bool muted)
{
    m_muted = muted;
    say({u"set_property"_s, u"mute"_s, muted});
    Q_EMIT changed();
}

void Player::stop()
{
    if (m_state == Idle)
        return;
    if (m_screen)
        return close();
    say({u"stop"_s});
    rest();
}

/// Nothing is shown any more, and for a moment it waits for the next.
void Player::rest()
{
    // The words would now say "(unavailable)" where the time was.
    say({u"set_property"_s, u"osd-msg1"_s, QString()});
    m_lingers.start();
    set(Idle);
}

void Player::close()
{
    m_lingers.stop();
    m_starts.stop();
    m_open = false;
    if (m_process) {
        m_process->disconnect(this);
        connect(m_process, &QProcess::finished, m_process, &QObject::deleteLater);
        // Everything in there ends with the first of them.
        m_process->kill();
        if (m_process->state() == QProcess::NotRunning)
            m_process->deleteLater();
        m_process = nullptr;
        m_line->disconnect(this);
        m_line->deleteLater();
        m_line = nullptr;
        delete std::exchange(m_cell, nullptr);
    }
    const bool was = m_state != Idle;
    m_state = Idle;
    if (was)
        Q_EMIT changed();
}

void Player::ended(int code)
{
    const State was = m_state;
    close();
    if (was == Loading && code != endedByHand)
        Q_EMIT failed();
    else
        Q_EMIT closed();
}
