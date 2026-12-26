#include "listen.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>
#include <csignal>
#include <sys/prctl.h>

using namespace Qt::StringLiterals;

/// The large one understands more, and takes three times as long. On a weak processor nobody would wait for it.
static bool strong()
{
#if defined(__x86_64__)
    return QThread::idealThreadCount() >= 4 && __builtin_cpu_supports("avx2");
#else
    return false;
#endif
}

Listen::Listen(const QString &folder, const QString &kept, QObject *parent)
    : QObject(parent)
    , m_folder(folder)
    , m_kept(kept.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/crumpet-speech"_s : kept)
    , m_settings(u"crumpet-home"_s, u"settings"_s)
{
    QFile list(folder + u"/models"_s);
    if (list.open(QIODevice::ReadOnly))
        while (!list.atEnd()) {
            // Name, size, sum, address: the small one first, the large one after it.
            const QStringList parts = QString::fromUtf8(list.readLine()).simplified().split(u' ');
            if (parts.size() != 4 || parts[0].startsWith(u'#') || (!m_name.isEmpty() && !strong()))
                continue;
            m_name = parts[0];
            m_size = parts[1].toLongLong();
            m_from = QUrl(parts[3]).host();
        }

    // When the home screen crashes, no microphone stays on, and no download that nobody can stop.
    for (QProcess *one : {&m_recorder, &m_reader, &m_get, &m_try})
        one->setChildProcessModifier([] { ::prctl(PR_SET_PDEATHSIG, SIGTERM); });
    m_late.setSingleShot(true);
    connect(&m_late, &QTimer::timeout, this, [this] {
        const QString why = m_does == "hears"_L1 ? u"deaf"_s : u"slow"_s;
        cancel();
        Q_EMIT failed(why);
    });
    m_recorder.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(&m_recorder, &QProcess::readyReadStandardOutput, this, [this] {
        const QByteArray sound = m_recorder.readAllStandardOutput();
        if (m_does != "hears"_L1)
            return;
        m_late.start(deaf); // While sound comes, the ear says when it is enough.
        const Ear::State state = m_ear->hear(sound);
        Q_EMIT leveled();
        if (state == Ear::Done)
            read();
        else if (state == Ear::Nothing) {
            end();
            Q_EMIT failed(u"quiet"_s);
        }
    });
    const auto deaf = [this] {
        if (m_does != "hears"_L1)
            return;
        end();
        Q_EMIT failed(u"deaf"_s);
    };
    connect(&m_recorder, &QProcess::finished, this, deaf);
    connect(&m_recorder, &QProcess::errorOccurred, this, [deaf](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            deaf();
    });
    m_reader.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    const auto done = [this](bool well) {
        if (m_does != "thinks"_L1)
            return;
        const QString words = wordsOf(QString::fromUtf8(m_reader.readAllStandardOutput()));
        end();
        if (well)
            Q_EMIT heard(words);
        else
            Q_EMIT failed(u"broken"_s);
    };
    connect(&m_reader, &QProcess::finished, this, [done](int code, QProcess::ExitStatus status) { done(status == QProcess::NormalExit && code == 0); });
    connect(&m_reader, &QProcess::errorOccurred, this, [done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            done(false);
    });

    m_look.setInterval(1000);
    connect(&m_look, &QTimer::timeout, this, &Listen::changed);
    m_get.setProcessChannelMode(QProcess::ForwardedChannels);
    connect(&m_get, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        if (status == QProcess::NormalExit && !code)
            tryOut();
        else
            arrived(status == QProcess::NormalExit && code == 2 ? u"full"_s : u"lost"_s);
    });
    connect(&m_get, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            arrived(u"lost"_s);
    });
    m_try.setStandardOutputFile(QProcess::nullDevice());
    m_try.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(&m_try, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        if (status != QProcess::NormalExit || code)
            arrived(u"unable"_s);
        else if (!m_again && m_tooLong.remainingTime() < 2 * bearable)
            tryOut(true);
        else
            arrived({});
    });
    connect(&m_try, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            arrived(u"unable"_s);
    });
    m_tooLong.setSingleShot(true);
    connect(&m_tooLong, &QTimer::timeout, this, [this] {
        stop(m_try);
        if (m_again)
            arrived(u"weak"_s);
        else
            tryOut(true);
    });
}

Listen::~Listen()
{
    for (QProcess *one : {&m_recorder, &m_reader, &m_get, &m_try}) {
        one->disconnect(this);
        one->terminate();
        if (!one->waitForFinished(1000))
            one->kill();
    }
}

bool Listen::able() const
{
    return !m_name.isEmpty() && !QStandardPaths::findExecutable(u"whisper-cli"_s).isEmpty() && !QStandardPaths::findExecutable(u"pw-record"_s).isEmpty();
}

bool Listen::here() const
{
    return m_size && QFileInfo(file()).size() == m_size;
}

bool Listen::ready() const
{
    return able() && here() && m_settings.value("speech/tried").toString() == m_name;
}

int Listen::got() const
{
    if (m_try.state() != QProcess::NotRunning)
        return 100;
    if (m_get.state() == QProcess::NotRunning)
        return -1;
    return m_size ? int(qMin<qint64>(99, QFileInfo(file() + u".part"_s).size() * 100 / m_size)) : 0;
}

void Listen::begin(const QString &hint)
{
    cancel();
    if (!ready())
        return;
    m_hint = hint.simplified();
    m_ear = std::make_unique<Ear>();
    m_does = u"hears"_s;
    m_late.start(deaf);
    // A crash while it listens does not write the voice to the disk. The programs started here inherit it.
    rlimit dumps{};
    if (::getrlimit(RLIMIT_CORE, &dumps) == 0) {
        m_dumps = std::exchange(dumps.rlim_cur, 0);
        ::setrlimit(RLIMIT_CORE, &dumps);
    }
    m_recorder.start(u"pw-record"_s, {u"--rate"_s, QString::number(Ear::rate), u"--channels"_s, u"1"_s, u"--format"_s, u"s16"_s, u"--raw"_s, u"-"_s});
    Q_EMIT changed();
}

void Listen::finish()
{
    if (m_does != "hears"_L1)
        return;
    if (m_ear->finish() == Ear::Done)
        read();
    else {
        end();
        Q_EMIT failed(u"quiet"_s);
    }
}

void Listen::read()
{
    const QByteArray sound = m_ear->wav();
    m_does = u"thinks"_s;
    m_recorder.kill();
    m_late.start(patience);
    m_reader.start(u"whisper-cli"_s, how(m_language, m_hint));
    m_reader.write(sound);
    m_reader.closeWriteChannel();
    Q_EMIT changed();
}

QStringList Listen::how(const QString &language, const QString &hint) const
{
    // What it hears by "-" it only writes out with --output-txt.
    // It reads half a minute at a time, mostly silence here. 512 is the first ten seconds, in a third of the time.
    // Reading a doubtful sentence again up to five times, or in five ways at once, took longer and understood no more.
    return {u"-m"_s, file(), u"-l"_s, language, u"-t"_s, QString::number(qBound(1, QThread::idealThreadCount(), 4)), u"-ac"_s, u"512"_s,
        u"--no-fallback"_s, u"--beam-size"_s, u"1"_s, u"--best-of"_s, u"1"_s,
        u"--suppress-nst"_s, u"--no-timestamps"_s, u"--no-prints"_s, u"--prompt"_s, hint, u"--output-txt"_s, u"-f"_s, u"-"_s};
}

/// Nothing goes on, and no sound is left.
void Listen::end()
{
    m_does.clear();
    m_late.stop();
    for (QProcess *one : {&m_recorder, &m_reader})
        if (one->state() != QProcess::NotRunning) {
            one->kill();
            one->waitForFinished(1000);
        }
    m_ear.reset();
    if (rlimit dumps{}; ::getrlimit(RLIMIT_CORE, &dumps) == 0) {
        dumps.rlim_cur = m_dumps;
        ::setrlimit(RLIMIT_CORE, &dumps);
    }
    Q_EMIT changed();
}

void Listen::cancel()
{
    if (!m_does.isEmpty())
        end();
}

QString Listen::wordsOf(const QString &written)
{
    static const QRegularExpression sounds(u"\\[[^\\]]*\\]|\\([^)]*\\)|（[^）]*）|\\*[^*]*\\*|♪"_s), ends(u"[\\s.!,。！，।]+$"_s);
    return QString(written).remove(sounds).simplified().remove(ends);
}

void Listen::get()
{
    if (!able() || ready() || got() >= 0)
        return;
    m_settings.remove("speech/weak");
    m_settings.setValue("speech/offered", true); // Also from the settings: whoever erases it there knows of it.
    m_settings.setValue("speech/comes", true);
    m_settings.sync(); // Also for when the power goes.
    // Here already, but the TV was turned off before it was tried.
    if (here()) {
        tryOut();
        return;
    }
    m_get.start(m_folder + u"/get"_s, {m_name, m_kept});
    m_look.start();
    Q_EMIT changed();
}

/// Reads a second of a tone. That takes as long as a sentence, so it is known whether anybody would wait for one.
void Listen::tryOut(bool again)
{
    m_again = again;
    m_look.stop();
    QByteArray tone;
    for (int i = 0; i < Ear::rate; ++i)
        tone.append('\0').append(char(i / 36 % 2 ? 16 : -16)); // Little-endian, 222 times a second.
    Ear ear;
    ear.hear(QByteArray(Ear::rate, '\0') + tone);
    ear.finish();
    m_tooLong.start(again ? bearable : 3 * bearable);
    // In Hindi it hears long nonsense in a tone, which takes twice as long.
    m_try.start(u"whisper-cli"_s, how(u"en"_s, {}));
    m_try.write(ear.wav());
    m_try.closeWriteChannel();
    Q_EMIT changed();
}

/// The end of fetching it and trying it, with what went wrong.
void Listen::arrived(const QString &why)
{
    m_look.stop();
    m_tooLong.stop();
    m_settings.setValue("speech/comes", false);
    if (why.isEmpty())
        m_settings.setValue("speech/tried", m_name);
    if (why == "unable"_L1) {
        forget();
        setOffered(true); // There is no use in offering it again.
    }
    if (why == "weak"_L1) {
        m_settings.setValue("speech/weak", true);
        setOffered(false); // Whoever was not there to read it is told the next time.
    }
    Q_EMIT changed();
    if (why.isEmpty())
        Q_EMIT came();
    else
        Q_EMIT failed(why);
}

void Listen::stop(QProcess &one)
{
    if (one.state() == QProcess::NotRunning)
        return;
    one.blockSignals(true);
    one.terminate();
    if (!one.waitForFinished(2000)) {
        one.kill();
        one.waitForFinished(1000);
    }
    one.blockSignals(false);
}

void Listen::forget()
{
    cancel();
    m_look.stop();
    m_tooLong.stop();
    stop(m_get);
    stop(m_try);
    QDir(m_kept).removeRecursively();
    m_settings.remove("speech/tried");
    m_settings.remove("speech/weak");
    m_settings.setValue("speech/comes", false);
    Q_EMIT changed();
}
