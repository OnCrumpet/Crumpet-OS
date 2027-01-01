#include "deck.h"
#include "stations.h"
#include <QJsonDocument>
#include <QUrl>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

void Deck::clear()
{
    m_place = m_length = 0;
    m_said.clear();
}

void Deck::play(const QList<Track> &tracks, int from, const QStringList &folders)
{
    if (from < 0 || from >= tracks.size())
        return;
    rest();
    m_tracks = tracks;
    m_folders = folders;
    m_bad = 0;
    m_toldMute = false;
    turn(from);
}

void Deck::rest()
{
    if (track().episode && m_place > 0 && m_state != Nothing)
        Q_EMIT rested(track(), m_place, length());
}

void Deck::setSpeed(double speed)
{
    m_speed = qBound(0.5, speed, 3.0);
    if (track().episode)
        say({u"set_property"_s, u"speed"_s, m_speed});
    Q_EMIT changed();
}

void Deck::turn(int to)
{
    m_at = to;
    m_tries = 0;
    clear();
    m_place = track().from;
    load();
}

void Deck::load()
{
    m_again.stop();
    if (track().address.isEmpty())
        return;
    const bool net = track().station || track().episode;
    // Without sound it begins anew, as that may be back by now.
    if (!m_process || m_mute || net != m_net || (!net && m_open != m_folders))
        begin(net);
    m_entries.clear();
    m_entry = -1;
    const int turn = ++m_turn;
    m_state = Opening;
    m_began = m_place;
    say({u"set_property"_s, u"pause"_s, false});
    // The path of a song begins with "/", so mpv takes it for no address, whatever is in it. With "file://" before
    // it a "%20" in a name would become a space.
    QJsonArray open{u"loadfile"_s, track().address, u"replace"_s};
    if (track().episode && m_place > 0) {
        open.append(-1);
        open.append(u"start="_s + QString::number(m_place));
    }
    if (net)
        say({u"set_property"_s, u"speed"_s, track().episode ? m_speed : 1.0});
    say(open, [this, turn, at = m_at](const QJsonObject &answer) {
        if (turn != m_turn)
            return;
        m_entry = answer[u"data"][u"playlist_entry_id"].toInt(-1);
        m_entries[m_entry] = at;
    });
    if (!net)
        append();
    Q_EMIT changed();
}

/// Tells mpv the next song early, so that there is no gap before it. When a broken one was over at once, mpv has
/// nothing to do by now, and begins with this one.
void Deck::append()
{
    if (track().station || track().episode || m_at + 1 >= m_tracks.size())
        return;
    say({u"loadfile"_s, m_tracks[m_at + 1].address, u"append-play"_s}, [this, turn = m_turn, at = m_at + 1](const QJsonObject &answer) {
        if (turn == m_turn)
            m_entries[answer[u"data"][u"playlist_entry_id"].toInt(-1)] = at;
    });
}

void Deck::pause(bool is)
{
    if (m_state == Nothing || is == (m_state == Paused))
        return;
    if (track().episode && ((is && m_state == Opening) || (!is && m_entries.isEmpty()))) {
        // While it is still being fetched, or after it was given up: it begins anew, where it was.
        m_again.stop();
        ++m_turn;
        m_entries.clear();
        m_entry = -1;
        m_tries = 0;
        if (is) {
            say({u"stop"_s});
            set(Paused);
        } else {
            load();
        }
    } else if (!track().station) {
        say({u"set_property"_s, u"pause"_s, is});
        if (is)
            rest();
        set(is ? Paused : Playing);
    } else if (is) {
        // It is live. What would be kept meanwhile is old when one comes back, and costs the station and the line.
        m_again.stop();
        ++m_turn;
        m_entries.clear();
        m_entry = -1;
        say({u"stop"_s});
        set(Paused);
    } else {
        m_tries = 0;
        clear();
        load();
    }
}

void Deck::step(int by)
{
    if (m_tracks.isEmpty())
        return;
    if (track().episode) {
        seek(m_place + (by > 0 ? 30 : -15));
        return;
    }
    int to = m_at + by;
    if (track().station)
        to = int((to % m_tracks.size() + m_tracks.size()) % m_tracks.size());
    if (to < 0)
        to = 0;
    if (to >= m_tracks.size())
        return;
    m_bad = 0;
    turn(to);
}

/// To the beginning first, as every player does.
void Deck::previous()
{
    if (!track().station && !track().episode && m_place > 4)
        seek(0);
    else
        step(-1);
}

void Deck::seek(int to)
{
    if (track().station || m_state == Nothing || m_state == Opening || length() <= 0)
        return;
    m_place = qBound(0, to, length() - 1);
    say({u"seek"_s, m_place, u"absolute"_s});
    Q_EMIT moved();
}

void Deck::stop()
{
    m_again.stop();
    rest();
    ++m_turn;
    m_tracks.clear();
    m_at = -1;
    clear();
    close();
    set(Nothing);
}

void Deck::renew(const QString &id, const QString &address)
{
    for (Track &one : m_tracks)
        if (one.station && one.id == id)
            one.address = address;
    if (track().id == id && m_state != Playing) {
        m_tries = 0;
        load();
    }
}

void Deck::begin(bool net)
{
    close();
    m_net = net;
    m_mute = false;
    m_open = net ? QStringList() : m_folders;
    int ends[2];
    if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends)) {
        qWarning("There is no way to talk to mpv");
        return;
    }
    m_line = new QLocalSocket(this);
    m_line->setSocketDescriptor(ends[0]);
    connect(m_line, &QLocalSocket::readyRead, this, [this, line = m_line] {
        while (line == m_line && line->canReadLine())
            hear(QJsonDocument::fromJson(line->readLine()).object());
    });
    QStringList line = m_wall(m_open, net);
    line << u"mpv"_s << u"--no-config"_s << u"--idle=yes"_s << u"--load-scripts=no"_s << u"--ytdl=no"_s << u"--osc=no"_s << u"--load-console=no"_s
         << u"--load-stats-overlay=no"_s << u"--load-select=no"_s << u"--load-positioning=no"_s << u"--load-commands=no"_s << u"--load-context-menu=no"_s
         << u"--input-ipc-client=fd://3"_s << u"--input-terminal=no"_s << u"--input-media-keys=no"_s << u"--input-default-bindings=no"_s << u"--msg-level=all=warn"_s
         // Only what is heard. Pictures and texts in a song or a station are more that could be broken.
         << u"--vid=no"_s << u"--sid=no"_s << u"--audio-display=no"_s << u"--force-window=no"_s << u"--autoload-files=no"_s << u"--cover-art-auto=no"_s
         << u"--ao=pulse,null"_s << u"--audio-client-name=Listen"_s << u"--gapless-audio=weak"_s
         // As loud as the song before, where that is written in it. Within an album what was quiet stays quiet.
         << u"--replaygain=album"_s << u"--demuxer-max-bytes=16MiB"_s << u"--demuxer-max-back-bytes=4MiB"_s;
    if (net) // A list of addresses that a station sends leads to other addresses, and to nothing else.
        line << u"--network-timeout=15"_s << u"--cache=yes"_s << u"--user-agent=CrumpetOS-Listen/1.0"_s
             << u"--demuxer-lavf-o=protocol_whitelist=[http,https,tcp,tls,crypto,data,httpproxy]"_s;
    else // Not for a station: the second address in its list would be listened to as well, and go on after a stop.
        line << u"--prefetch-playlist=yes"_s;
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::ForwardedChannels);
    m_process->setStandardInputFile(QProcess::nullDevice());
    m_process->setChildProcessModifier([end = ends[1]] {
        if (end == 3)
            ::fcntl(3, F_SETFD, 0);
        else
            ::dup2(end, 3);
    });
    const auto ended = [this, process = m_process] {
        if (process != m_process)
            return;
        // Something in what it played broke it. That counts like an error in it.
        qWarning("mpv ended by itself");
        close();
        if (m_state == Playing || m_state == Opening)
            over(u"error"_s);
        else if (m_state == Paused && !track().station && !track().episode)
            stop();
    };
    connect(m_process, &QProcess::finished, this, ended);
    connect(m_process, &QProcess::errorOccurred, this, [ended](QProcess::ProcessError error) { if (error == QProcess::FailedToStart) ended(); }, Qt::QueuedConnection);
    const QString program = line.takeFirst();
    m_process->start(program, line);
    ::close(ends[1]);
    int id = 0;
    for (const auto *what : {"time-pos", "duration", "metadata", "current-ao"})
        say({u"observe_property"_s, ++id, QLatin1StringView(what)});
}

void Deck::close()
{
    m_answers.clear();
    m_entries.clear();
    m_entry = -1;
    if (QProcess *process = std::exchange(m_process, nullptr)) {
        process->disconnect(this);
        connect(process, &QProcess::finished, process, &QObject::deleteLater);
        process->kill();
        if (process->state() == QProcess::NotRunning)
            process->deleteLater();
    }
    if (QLocalSocket *line = std::exchange(m_line, nullptr)) {
        line->disconnect(this);
        line->deleteLater();
    }
}

void Deck::say(const QJsonArray &what, std::function<void(const QJsonObject &)> answered)
{
    if (!m_line)
        return;
    QJsonObject out{{u"command"_s, what}};
    if (answered) {
        out[u"request_id"_s] = ++m_asked;
        m_answers[m_asked] = std::move(answered);
    }
    m_line->write(QJsonDocument(out).toJson(QJsonDocument::Compact) + '\n');
}

void Deck::hear(const QJsonObject &said)
{
    const QString event = said[u"event"].toString();
    if (event.isEmpty()) {
        if (const auto answered = m_answers.take(said[u"request_id"].toInt()))
            answered(said);
    } else if (event == "property-change"_L1) {
        const QString name = said[u"name"].toString();
        const QJsonValue now = said[u"data"];
        if (name == "current-ao"_L1 && now == "null"_L1) {
            // mpv goes on without a sound when it finds no way to make one, and says that it plays.
            m_mute = true;
            if (!std::exchange(m_toldMute, true))
                Q_EMIT silent();
        } else if (name == "current-ao"_L1 && now.isString()) {
            m_toldMute = false;
        }
        if (m_state != Playing && m_state != Paused)
            return; // Still about the one before.
        if (name == "time-pos"_L1 && now.isDouble()) {
            if (const int place = int(now.toDouble()); place != m_place) {
                m_place = place;
                // It has run for a while, so the next break is a new one.
                if (place > m_began + 30)
                    m_tries = 0;
                Q_EMIT moved();
            }
        } else if (name == "duration"_L1 && !track().station && now.toInt(int(now.toDouble())) != m_length) {
            m_length = int(now.toDouble());
            Q_EMIT changed();
        } else if (name == "metadata"_L1 && track().station) {
            QString text;
            for (const auto &key : {u"icy-title"_s, u"title"_s})
                if (text.isEmpty())
                    text = stations::nowOf(now[key].toString(), track().title);
            if (text != m_said) {
                m_said = text;
                Q_EMIT changed();
            }
        }
    } else if (event == "start-file"_L1) {
        const int entry = said[u"playlist_entry_id"].toInt(-1), at = m_entries.value(entry, -1);
        m_entry = entry;
        if (at < 0 || at == m_at)
            return;
        // mpv went on to the song that it was told early.
        m_at = at;
        m_tries = 0;
        clear();
        // It drops what is over, and learns of the one after.
        say({u"playlist-clear"_s});
        append();
        set(Opening);
    } else if (event == "playback-restart"_L1) {
        if (m_state != Opening || m_entries.value(m_entry, -1) != m_at)
            return;
        m_bad = 0;
        set(Playing);
        // Said while it opened, when it could still have been about the one before.
        for (const auto *what : {"duration", "metadata"})
            say({u"get_property"_s, QLatin1StringView(what)}, [this, what, turn = m_turn, at = m_at](const QJsonObject &answer) {
                if (turn == m_turn && at == m_at && answer.contains(u"data"))
                    hear({{u"event"_s, u"property-change"_s}, {u"name"_s, QLatin1StringView(what)}, {u"data"_s, answer[u"data"]}});
            });
    } else if (event == "end-file"_L1) {
        const QString why = said[u"reason"].toString();
        const int entry = said[u"playlist_entry_id"].toInt(-1);
        // "stop" is what was asked for.
        if (entry != m_entry || !m_entries.contains(entry) || (why != "eof"_L1 && why != "error"_L1 && why != "redirect"_L1))
            return;
        if (!track().station) {
            // A list of other addresses is no episode.
            if (why != "redirect"_L1 || track().episode)
                over(why == "redirect"_L1 ? u"error"_s : why);
            return;
        }
        m_entries.remove(entry);
        if (why == "redirect"_L1) {
            // A list of addresses that lead to the station. Their numbers follow each other. Nobody waits for more than
            // a few of them.
            const int first = said[u"playlist_insert_id"].toInt(-1), count = qMin(said[u"playlist_insert_num_entries"].toInt(1), 8);
            for (int i = 0; first >= 0 && i < count; ++i)
                m_entries[first + i] = m_at;
        }
        if (m_entries.isEmpty()) {
            over(why);
        } else if (m_state == Playing) {
            // mpv goes on to the next address by itself.
            clear();
            set(Opening);
        }
    }
}

void Deck::over(const QString &why)
{
    if (track().episode) {
        if (m_state == Paused) { // The line was given up meanwhile. OK opens another.
            m_entries.clear();
            m_entry = -1;
            return;
        }
        // A line that breaks looks like the end as well. When it ends there a second time, the length was wrong.
        if (why == "eof"_L1 && (m_length <= 0 || m_place >= m_length - 20 || (m_tries > 0 && m_place <= m_began + 3))) {
            const Track whole = track();
            m_place = 0; // Nobody is to go on from here.
            stop();
            Q_EMIT heard(whole);
            Q_EMIT finished();
            return;
        }
        m_entries.clear();
        m_entry = -1;
        say({u"stop"_s});
        if (m_tries < waits.size()) {
            m_state = Opening;
            m_again.start(waits[m_tries++]);
            Q_EMIT changed();
            return;
        }
        const Track gone = track();
        rest();
        set(Paused); // OK tries it again.
        Q_EMIT failed(gone);
        return;
    }
    if (track().station) {
        m_state = Opening;
        clear();
        m_entries.clear();
        m_entry = -1;
        // Or it would go on with what else is in a list, and nobody could stop it.
        say({u"stop"_s});
        if (m_tries < waits.size()) {
            m_again.start(waits[m_tries++]);
            Q_EMIT changed();
            return;
        }
        const Track gone = track();
        set(Paused); // OK tries it again.
        Q_EMIT failed(gone);
        return;
    }
    const bool more = m_at + 1 < m_tracks.size();
    if (why == "error"_L1) {
        const Track gone = track();
        // One can be broken. When none can be played, the stick was pulled out.
        if (++m_bad >= 5 || !more) {
            if (m_bad >= m_tracks.size() || m_bad >= 5) {
                stop();
                Q_EMIT failed(gone);
                return;
            }
        }
    }
    if (!more) {
        stop();
        Q_EMIT finished();
    } else if (!m_process) {
        // It broke mpv, so nobody goes on by itself.
        turn(m_at + 1);
    }
}
