#include "before.h"
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>
#include <memory>

using namespace Qt::StringLiterals;

Before::Before(QObject *parent) : QObject(parent), m_program(QStandardPaths::findExecutable(u"crumpet-os-old-system"_s)) {}

void Before::look()
{
    if (!m_program.isEmpty() && m_busy.isEmpty())
        run(u"look"_s, {});
}

void Before::copy(const QString &passphrase)
{
    // Never as an argument: every program can read those.
    if (m_busy.isEmpty())
        run(u"copy"_s, passphrase.toUtf8() + '\n');
}

void Before::remove()
{
    if (m_busy.isEmpty())
        run(u"remove"_s, {});
}

void Before::run(const QString &what, const QByteArray &line)
{
    if (what != "look"_L1) {
        m_busy = what;
        m_percent = 0;
        Q_EMIT changed();
    }
    auto *asked = new QProcess(this);
    const auto last = std::make_shared<QJsonObject>();
    const auto read = [this, asked, last] {
        while (asked->canReadLine() || (asked->state() == QProcess::NotRunning && asked->bytesAvailable())) {
            *last = QJsonDocument::fromJson(asked->readLine()).object();
            if (last->contains("percent"_L1) && m_percent != (*last)["percent"_L1].toInt()) {
                m_percent = (*last)["percent"_L1].toInt();
                Q_EMIT changed();
            }
        }
    };
    const auto over = [this, asked, what, last, read] {
        read();
        asked->deleteLater();
        if (what == "look"_L1) {
            // Something else may have begun meanwhile, and the answer is from before that.
            if (m_busy.isEmpty() && !last->contains("failed"_L1)) {
                m_is = *last;
                Q_EMIT changed();
            }
            return;
        }
        m_busy.clear();
        Q_EMIT changed();
        look();
        if (!last->contains("done"_L1))
            Q_EMIT couldNot(what, (*last)["failed"_L1].toString(u"other"_s), (*last)["detail"_L1].toObject());
        else if (what == "copy"_L1)
            Q_EMIT came((*last)["folder"_L1].toString());
        else
            Q_EMIT removed();
    };
    connect(asked, &QProcess::readyReadStandardOutput, this, read);
    connect(asked, &QProcess::finished, this, over);
    connect(asked, &QProcess::errorOccurred, this, [over](QProcess::ProcessError error) { if (error == QProcess::FailedToStart) over(); });
    asked->start(m_program, {what});
    asked->write(line);
    asked->closeWriteChannel();
}
