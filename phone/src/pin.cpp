#include "pin.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

Pin::Pin(QObject *parent) : QObject(parent), m_program(QStandardPaths::findExecutable(u"crumpet-os-protect"_s))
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
    asked->start(m_program, {u"lock-screen"_s, u"status"_s});
}

void Pin::choose(const QString &pin, const QString &old)
{
    auto *asked = new QProcess(this);
    connect(asked, &QProcess::finished, this, [this, asked](int code) {
        const QString why = QString::fromUtf8(asked->readAllStandardError()).trimmed();
        Q_EMIT chosen(code == 0 ? QString() : why.isEmpty() ? tr("That did not work.") : why);
        look();
        asked->deleteLater();
    });
    asked->start(m_program, {u"lock-screen"_s, u"choose"_s, pin.isEmpty() ? u"open"_s : u"ask"_s});
    // Never as an argument: every program can read those.
    asked->write((m_on ? old + u'\n' : QString()).toUtf8() + (pin.isEmpty() ? QString() : pin + u'\n').toUtf8());
    asked->closeWriteChannel();
}
