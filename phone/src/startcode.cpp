#include "startcode.h"
#include "../../home/src/pin.h"
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QVariant>
#include <ctime>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

/// Seconds since the start, with those that the phone slept, in which a timer stands still.
static qint64 clockNow()
{
    timespec now{};
    clock_gettime(CLOCK_BOOTTIME, &now);
    return now.tv_sec;
}

StartCode::StartCode(QObject *parent) : QObject(parent), m_program(QStandardPaths::findExecutable(u"crumpet-os-start-code"_s))
{
    m_forget.setSingleShot(true);
    m_forget.setInterval(15min);
    connect(&m_forget, &QTimer::timeout, this, &StartCode::forgetRecovery);
    if (can())
        look();
}

void StartCode::hear(const QString &status)
{
    const auto now = QJsonDocument::fromJson(status.toUtf8()).object();
    m_on = now["mode"_L1] == "ask"_L1;
    m_pins = now["pins"_L1].toVariant().toStringList();
    m_left = now["left"_L1].toBool();
    Q_EMIT changed();
}

void StartCode::run(const QStringList &what, const QStringList &lines, const Then &then)
{
    auto *asked = new QProcess(this);
    connect(asked, &QProcess::finished, this, [asked, then](int code, QProcess::ExitStatus how) {
        then(code == 0 && how == QProcess::NormalExit, QString::fromUtf8(asked->readAllStandardOutput()).trimmed(), QString::fromUtf8(asked->readAllStandardError()).trimmed());
        asked->deleteLater();
    });
    connect(asked, &QProcess::errorOccurred, this, [asked, then](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        then(false, {}, {});
        asked->deleteLater();
    });
    asked->start(m_program, what);
    // Never as an argument: every program can read those.
    for (const QString &line : lines)
        asked->write(line.toLatin1() + '\n');
    asked->closeWriteChannel();
}

void StartCode::look()
{
    if (!m_recovery.isEmpty() && clockNow() - m_shown >= 15 * 60)
        forgetRecovery();
    run({u"status"_s}, {}, [this](bool worked, const QString &said, const QString &) {
        if (worked) // What was known before is better than a guess.
            hear(said);
    });
}

void StartCode::choose(const QString &code, const QString &old)
{
    // The system reads the old one first only if there is one. If that changed elsewhere, the old one would become the
    // new one.
    run({u"status"_s}, {}, [this, code, old](bool worked, const QString &said, const QString &) {
        if (worked)
            hear(said);
        if (!worked || (m_on ? 1 : m_pins.size()) != (old.isEmpty() ? 0 : old.count(u'\n') + 1)) {
            Q_EMIT chosen(worked ? tr("Meanwhile the start code was changed elsewhere. Nothing was done here.") : tr("The start code could not be kept. Nothing is lost. Try again."), false);
            return;
        }
        QStringList lines;
        for (const QString &line : {old, code})
            if (!line.isEmpty())
                lines << line;
        m_busy = true;
        Q_EMIT changed();
        run({u"choose"_s, code.isEmpty() ? u"open"_s : u"ask"_s}, lines, [this, code](bool worked, const QString &key, const QString &why) {
            m_busy = false;
            if (worked) {
                m_on = !code.isEmpty();
                m_recovery = key;
                m_forget.start();
                m_shown = clockNow();
            }
            Q_EMIT changed();
            look();
            const QHash<QString, QString> known{
                {u"That is not the start code."_s, tr("That is neither the start code nor the recovery key.")},
                {u"That code is too easy to guess."_s, tr("That code is too easy to guess.")},
                {u"The code counts, but an old key could not be destroyed. Restart the phone and choose a code once more."_s,
                 tr("The code counts, but an old key could not be destroyed. Restart the phone and choose a code once more.")},
                {u"This can only be done by someone at the device."_s, tr("This can only be done by someone at the device.")}};
            const QString left = known.value(why); // It can work, and still have something to say.
            const QString failed = tr("The start code could not be kept. Nothing is lost. Try again.");
            // What is said of a PIN has words of its own already.
            const bool ofPin = why.contains("PIN"_L1) && !why.contains('\n'_L1);
            Q_EMIT chosen(worked ? left : ofPin ? Pin::inWords(why) : known.value(why, failed), why == "That is not the start code."_L1 || why == "That is not the PIN."_L1);
        });
    });
}

void StartCode::forgetRecovery()
{
    m_recovery.fill(u'0');
    m_recovery.clear();
    Q_EMIT changed();
}
