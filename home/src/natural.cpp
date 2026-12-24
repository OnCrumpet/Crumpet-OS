#include "natural.h"
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QStandardPaths>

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
            const QList<QByteArray> parts = list.readLine().simplified().split(' ');
            if (parts.size() >= 5 && !parts[0].startsWith('#'))
                m_sizes[QString::fromUtf8(parts[0])] += parts[2].toLongLong();
        }

    m_again.setSingleShot(true);
    m_again.setInterval(60000);
    connect(&m_again, &QTimer::timeout, this, [this] { goOn(m_fetching); });
    m_look.setInterval(1000);
    connect(&m_look, &QTimer::timeout, this, &Natural::changed);
    m_get.setProcessChannelMode(QProcess::ForwardedChannels);
    connect(&m_get, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_look.stop();
        const QString language = m_fetching;
        if (status == QProcess::NormalExit && code == 0) {
            Q_EMIT arrived(language);
        } else if (status == QProcess::NormalExit && code == 2) {
            m_failed = language;
            m_settings.remove("natural/" + language);
        } else if (wanted(language)) {
            m_again.start();
        }
        Q_EMIT changed();
    });

    m_speaker.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(&m_speaker, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_speaker.canReadLine()) {
            const QString sound = QString::fromUtf8(m_speaker.readLine()).trimmed();
            m_waiting = false;
            if (m_stale)
                QFile::remove(sound);
            else
                m_ready << sound;
            m_stale = false;
            m_asked.clear();
            ask();
            play();
        }
    });
    connect(&m_speaker, &QProcess::finished, this, [this] {
        // Someone who sees nothing must not be left in silence.
        QStringList left = m_lines;
        if (m_waiting && !m_stale)
            left.prepend(m_asked);
        const QString language = m_running;
        m_running.clear();
        m_lines.clear();
        m_waiting = m_stale = false;
        qWarning() << "The natural voice stopped.";
        Q_EMIT broke(left.join(u'\n'), language);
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
}

Natural::~Natural()
{
    for (QProcess *one : {&m_get, &m_speaker, &m_player}) {
        one->disconnect(this);
        one->terminate();
        one->waitForFinished(1000);
    }
}

bool Natural::here(const QString &language) const
{
    return size(language) && QFile::exists(kept(language) + u"/voice.onnx"_s);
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
            m_running.clear();
            hush();
            m_lines.clear();
            m_speaker.blockSignals(true);
            m_speaker.kill();
            m_speaker.waitForFinished(1000);
            m_speaker.blockSignals(false);
            m_waiting = m_stale = false;
        }
        QDir(kept(language)).removeRecursively();
        QDir(kept(u"new-"_s + language)).removeRecursively();
    }
    Q_EMIT changed();
}

void Natural::goOn(const QString &language)
{
    if (!size(language) || !wanted(language) || here(language) || m_get.state() != QProcess::NotRunning)
        return;
    m_again.stop();
    m_fetching = language;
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
    m_lines = text.split(u'\n', Qt::SkipEmptyParts);
    if (m_running != language) {
        m_speaker.blockSignals(true);
        m_speaker.kill();
        m_speaker.waitForFinished(1000);
        m_speaker.blockSignals(false);
        m_waiting = m_stale = false;
        m_running = language;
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
}

void Natural::play()
{
    if (m_player.state() != QProcess::NotRunning)
        return;
    if (!m_ready.isEmpty())
        m_player.start(u"pw-play"_s, {m_ready.takeFirst()});
    else if (!m_waiting && m_lines.isEmpty())
        Q_EMIT said();
}

void Natural::hush()
{
    m_lines.clear();
    m_stale = m_waiting;
    for (const QString &sound : std::as_const(m_ready))
        QFile::remove(sound);
    m_ready.clear();
    if (m_player.state() == QProcess::NotRunning)
        return;
    // Its end is not the end of what is said.
    m_player.blockSignals(true);
    m_player.kill();
    m_player.waitForFinished(1000);
    m_player.blockSignals(false);
    QFile::remove(m_player.arguments().value(0));
}
