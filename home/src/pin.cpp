#include "pin.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

Pin::Pin(Of of, QObject *parent) : QObject(parent), m_of(of), m_program(QStandardPaths::findExecutable(u"crumpet-os-protect"_s))
{
    if (can())
        look();
}

void Pin::look()
{
    auto *asked = new QProcess(this);
    connect(asked, &QProcess::finished, this, [this, asked] {
        m_on = QJsonDocument::fromJson(asked->readAllStandardOutput())["mode"_L1] == "ask"_L1;
        Q_EMIT changed();
        asked->deleteLater();
    });
    asked->start(m_program, with({u"status"_s}));
}

void Pin::choose(const QString &pin, const QString &old)
{
    auto *asked = new QProcess(this);
    connect(asked, &QProcess::finished, this, [this, asked](int code) {
        const QString why = QString::fromUtf8(asked->readAllStandardError()).trimmed();
        look();
        Q_EMIT chosen(code == 0 ? QString() : why.isEmpty() ? tr("The PIN could not be kept.") : inWords(why), why == "That is not the PIN."_L1);
        asked->deleteLater();
    });
    connect(asked, &QProcess::errorOccurred, this, [this, asked](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        Q_EMIT chosen(tr("The PIN could not be kept."), false);
        asked->deleteLater();
    });
    asked->start(m_program, with({u"choose"_s, pin.isEmpty() ? u"open"_s : u"ask"_s}));
    // Never as an argument: every program can read those.
    asked->write((m_on ? old + u'\n' : QString()).toUtf8() + (pin.isEmpty() ? QString() : pin + u'\n').toUtf8());
    asked->closeWriteChannel();
}

QString Pin::inWords(const QString &why)
{
    static const QRegularExpression wait(u"^Too many wrong PINs\\. Try again in (\\d+) minutes\\.$"_s);
    if (const auto found = wait.match(why); found.hasMatch())
        return tr("Too many wrong PINs. Try again in %1 minutes.").arg(found.captured(1));
    const QHash<QString, QString> known{
        {u"Too many wrong PINs. Try again in 1 minute."_s, tr("Too many wrong PINs. Try again in 1 minute.")},
        {u"That is not the PIN."_s, tr("That is not the PIN.")},
        {u"Remove the children's profiles first."_s, tr("Remove the children's profiles first.")},
        {u"This could not be kept. The disk may be full."_s, tr("This could not be kept. The storage may be full.")},
        {u"This can only be done by someone at the device."_s, tr("This can only be done by someone at the device.")},
    };
    return known.value(why, why);
}
