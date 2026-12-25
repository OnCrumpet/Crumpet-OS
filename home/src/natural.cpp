#include "natural.h"
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>

using namespace Qt::StringLiterals;

Natural::Natural(const QString &folder, const QString &kept, QObject *parent)
    : QObject(parent)
    , m_folder(folder)
    , m_kept(kept.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/crumpet-voices"_s : kept)
    , m_settings(u"crumpet-home"_s, u"settings"_s)
    , m_sounds(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/crumpet-voice"_s)
{
    QFile list(folder + u"/voices"_s);
    if (QFile::exists(folder + u"/piper"_s) && list.open(QIODevice::ReadOnly))
        while (!list.atEnd()) {
            const QByteArray line = list.readLine().simplified();
            const QList<QByteArray> parts = line.split(' ');
            if (parts.size() < 5 || parts[0].startsWith('#'))
                continue;
            const QString language = QString::fromUtf8(parts[0]), site = QUrl(QString::fromUtf8(parts[4])).host();
            m_sizes[language] += parts[2].toLongLong();
            m_lists[language] += line + '\n';
            if (!m_sites[language].contains(site))
                m_sites[language] << site;
        }

    m_again.setSingleShot(true);
    connect(&m_again, &QTimer::timeout, this, [this] {
        const QString language = m_fetching;
        goOn(language);
        // Someone else got it meanwhile, such as the setup's own download.
        if (current(language)) {
            Q_EMIT arrived(language, m_first);
            Q_EMIT changed();
        }
    });
    m_look.setInterval(1000);
    connect(&m_look, &QTimer::timeout, this, &Natural::changed);
    m_get.setProcessChannelMode(QProcess::ForwardedChannels);
    connect(&m_get, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_look.stop();
        const QString language = m_fetching;
        if (status == QProcess::NormalExit && code == 0) {
            Q_EMIT arrived(language, m_first);
        } else if (status == QProcess::NormalExit && code == 2 && here(language)) {
            // The older one stays, and the next start asks again.
        } else if (status == QProcess::NormalExit && code == 2) {
            m_failed = language;
            m_settings.remove("natural/" + language);
        } else if (wanted(language)) {
            m_again.start(waits);
        }
        // Another language was chosen meanwhile.
        if (!m_then.isEmpty())
            goOn(std::exchange(m_then, {}));
        Q_EMIT changed();
    });

    m_late.setSingleShot(true);
    // What it has not said by then goes the way of a voice that stopped.
    connect(&m_late, &QTimer::timeout, this, [this] {
        m_slow = true;
        m_speaker.kill();
    });
    m_speaker.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(&m_speaker, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_speaker.canReadLine()) {
            const QString sound = QString::fromUtf8(m_speaker.readLine()).trimmed();
            m_waiting = m_fresh = false;
            m_late.stop();
            const bool stale = std::exchange(m_stale, false);
            if (stale)
                QFile::remove(sound);
            else
                m_ready << sound;
            m_asked.clear();
            ask();
            // The end of what was silenced is not the end of anything.
            if (!stale)
                play();
        }
    });
    connect(&m_speaker, &QProcess::finished, this, [this] {
        // Someone who sees nothing must not be left in silence.
        QStringList left = m_lines;
        const bool stale = m_waiting && m_stale;
        if (m_waiting && !stale)
            left.prepend(m_asked);
        const QString language = m_running;
        m_worked = !m_fresh && !m_slow;
        m_running.clear();
        m_lines.clear();
        m_waiting = m_stale = false;
        m_late.stop();
        qWarning() << "The natural voice stopped.";
        // The other voice comes after what this one has ready, not on top of it.
        m_left = left.join(u'\n');
        m_leftLanguage = language;
        if (m_left.isEmpty())
            Q_EMIT broke({}, language, m_worked);
        // The end of what was silenced is not the end of anything.
        if (!stale || !m_left.isEmpty())
            play();
    });
    connect(&m_speaker, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            Q_EMIT m_speaker.finished(-1, QProcess::CrashExit);
    });
    m_player.setProgram(u"pw-play"_s);
    m_player.setProcessChannelMode(QProcess::ForwardedChannels);
    connect(&m_player, &QProcess::finished, this, [this] {
        QFile::remove(m_player.arguments().value(0));
        play();
    });
    connect(&m_player, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            Q_EMIT m_player.finished(-1, QProcess::CrashExit);
    }, Qt::QueuedConnection);
}

Natural::~Natural()
{
    for (QProcess *one : {&m_get, &m_speaker, &m_player}) {
        one->disconnect(this);
        one->terminate();
        one->waitForFinished(1000);
    }
}

static QByteArray listOf(const QString &folder)
{
    QFile list(folder + u"/list"_s);
    return list.open(QIODevice::ReadOnly) ? list.readAll() : QByteArray();
}

bool Natural::here(const QString &language) const
{
    // After a power cut there may be a file with nothing in it.
    for (const QByteArray &line : listOf(kept(language)).split('\n')) {
        const QList<QByteArray> parts = line.split(' ');
        if (parts.value(1) == "voice.onnx")
            return QFileInfo(kept(language) + u"/voice.onnx"_s).size() == parts.value(2).toLongLong();
    }
    return false;
}

bool Natural::current(const QString &language) const
{
    return here(language) && listOf(kept(language)) == m_lists.value(language);
}

bool Natural::wanted(const QString &language) const
{
    return m_settings.value("natural/" + language, false).toBool();
}

void Natural::want(const QString &language, bool wanted)
{
    m_failed.clear();
    if (wanted) {
        m_settings.setValue("natural/" + language, true);
        goOn(language);
    } else {
        m_settings.remove("natural/" + language);
        if (m_fetching == language) {
            m_again.stop();
            m_get.terminate();
            m_get.waitForFinished(1000);
        }
        if (m_running == language) {
            hush();
            stop();
        }
        QDir(kept(language)).removeRecursively();
        QDir(kept(u"new-"_s + language)).removeRecursively();
    }
    Q_EMIT changed();
}

void Natural::goOn(const QString &language)
{
    if (!size(language) || !wanted(language) || current(language))
        return;
    if (m_get.state() != QProcess::NotRunning) {
        if (m_fetching != language)
            m_then = language;
        return;
    }
    m_again.stop();
    m_fetching = language;
    m_first = !here(language);
    // Said outright, so that both always mean the same place.
    QProcessEnvironment about = QProcessEnvironment::systemEnvironment();
    about.insert(u"XDG_DATA_HOME"_s, QFileInfo(m_kept).path());
    m_get.setProcessEnvironment(about);
    m_get.start(m_folder + u"/get"_s, {language});
    m_look.start();
    Q_EMIT changed();
}

int Natural::got(const QString &language) const
{
    qint64 all = 0;
    for (QDirIterator each(kept(u"new-"_s + language), QDir::Files); each.hasNext();)
        all += each.nextFileInfo().size();
    return size(language) ? qMin<qint64>(100, all * 100 / size(language)) : 0;
}

void Natural::say(const QString &text, const QString &language)
{
    hush();
    m_lines = pieces(text);
    if (m_lines.isEmpty()) {
        QMetaObject::invokeMethod(this, &Natural::said, Qt::QueuedConnection);
        return;
    }
    if (m_running != language) {
        stop();
        m_running = language;
        m_fresh = true;
        m_slow = false;
        const QString from = kept(language);
        m_speaker.start(m_folder + u"/piper"_s, {u"-m"_s, from + u"/voice.onnx"_s, u"--espeak-data"_s, u"/usr/share/espeak-ng-data"_s, u"--data-dir"_s, from + u"/words"_s, u"-d"_s, m_sounds.path()});
    }
    ask();
}

/// One line at a time, so that what is no longer wanted costs no more than one.
void Natural::ask()
{
    if (m_waiting || m_lines.isEmpty())
        return;
    m_asked = m_lines.takeFirst();
    m_waiting = true;
    m_speaker.write(m_asked.toUtf8() + '\n');
    m_late.start(m_fresh ? patience * 4 : patience);
}

void Natural::play()
{
    if (m_player.state() != QProcess::NotRunning)
        return;
    if (!m_ready.isEmpty())
        m_player.start(u"pw-play"_s, {m_ready.takeFirst()});
    else if (!m_left.isEmpty())
        Q_EMIT broke(std::exchange(m_left, {}), m_leftLanguage, m_worked);
    else if (!m_waiting && m_lines.isEmpty())
        Q_EMIT said();
}

void Natural::stop()
{
    m_running.clear();
    m_late.stop();
    m_speaker.blockSignals(true);
    m_speaker.kill();
    m_speaker.waitForFinished(1000);
    m_speaker.blockSignals(false);
    m_waiting = m_stale = false;
}

QStringList Natural::pieces(const QString &text)
{
    constexpr int most = 199, listens = 1000;
    QStringList all;
    for (QString line : text.split(u'\n', Qt::SkipEmptyParts)) {
        // Nobody listens to more of one thing.
        line = line.left(listens).simplified();
        while (line.size() > most) {
            static const QRegularExpression end(u"[.!?:;,…。？！、，؟।]\\s*"_s);
            qsizetype at = line.lastIndexOf(end, most - 2) + 1;
            if (at < most / 4)
                at = line.lastIndexOf(u' ', most - 1);
            if (at < most / 4)
                at = most - line[most - 1].isHighSurrogate();
            all << line.left(at).trimmed();
            line = line.mid(at).trimmed();
        }
        if (!line.isEmpty())
            all << line;
    }
    // In Chinese a line with nothing but foreign words and no full stop ends the program.
    static const QRegularExpression ends(u"[.!?:;,…。？！：；、，؟।]$"_s);
    for (QString &one : all)
        if (!one.contains(ends))
            one += u'.';
    return all;
}

bool Natural::hush()
{
    const bool busy = (m_waiting && !m_stale) || !m_lines.isEmpty() || !m_ready.isEmpty() || !m_left.isEmpty() || m_player.state() != QProcess::NotRunning;
    m_left.clear();
    m_lines.clear();
    m_stale = m_waiting;
    for (const QString &sound : std::as_const(m_ready))
        QFile::remove(sound);
    m_ready.clear();
    if (m_player.state() == QProcess::NotRunning)
        return busy;
    // Its end is not the end of what is said.
    m_player.blockSignals(true);
    m_player.kill();
    m_player.waitForFinished(1000);
    m_player.blockSignals(false);
    QFile::remove(m_player.arguments().value(0));
    return busy;
}
