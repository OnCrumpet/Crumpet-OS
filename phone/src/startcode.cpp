#include "startcode.h"
#include <QHash>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

StartCode::StartCode(QObject *parent) : QObject(parent), m_program(QStandardPaths::findExecutable(u"crumpet-os-start-code"_s))
{
    if (can())
        look();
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
    run({u"status"_s}, {}, [this](bool worked, const QString &said, const QString &) {
        if (!worked)
            return; // What was known before is better than a guess.
        m_on = QJsonDocument::fromJson(said.toUtf8())["mode"_L1] == "ask"_L1;
        Q_EMIT changed();
    });
}

void StartCode::choose(const QString &code, const QString &old)
{
    // The system reads the old one first only if there is one. If that changed elsewhere, the old one would become the
    // new one.
    run({u"status"_s}, {}, [this, code, old](bool worked, const QString &said, const QString &) {
        m_on = worked ? QJsonDocument::fromJson(said.toUtf8())["mode"_L1] == "ask"_L1 : m_on;
        Q_EMIT changed();
        if (!worked || m_on == old.isEmpty()) {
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
            }
            Q_EMIT changed();
            look();
            const QHash<QString, QString> known{
                {u"That is not the start code."_s, tr("That is neither the start code nor the recovery key.")},
                {u"That code is too easy to guess."_s, tr("That code is too easy to guess.")},
                {u"The code counts, but an old key could not be destroyed. Restart the phone and choose a code once more."_s,
                 tr("The code counts, but an old key could not be destroyed. Restart the phone and choose a code once more.")},
                {u"This can only be done by someone at the device."_s, tr("This can only be done by someone at the device.")}};
            const QString failed = tr("The start code could not be kept. Nothing is lost. Try again.");
            Q_EMIT chosen(worked ? QString() : known.value(why, failed), why == "That is not the start code."_L1);
        });
    });
}

void StartCode::forgetRecovery()
{
    m_recovery.fill(u'0');
    m_recovery.clear();
    Q_EMIT changed();
}
