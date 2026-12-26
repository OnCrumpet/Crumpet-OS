#include "phone.h"
#include <KWaylandExtras>
#include <QFile>
#include <QFutureWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QLocale>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QUuid>
#include <memory>

using namespace Qt::StringLiterals;

static const QString its = u"io.github.oncrumpet.remote"_s, program = u"crumpet-remote"_s;

Phone::Phone(int patience, int again, QObject *parent)
    : QObject(parent)
    , m_patience(patience)
{
    m_again.setSingleShot(true);
    m_again.setInterval(again);
    connect(&m_again, &QTimer::timeout, this, &Phone::look);
}

/// Its name in the language of the device, "" if it is not installed.
static QString nameOfIt()
{
    QFile file(QStandardPaths::locate(QStandardPaths::ApplicationsLocation, its + u".desktop"_s));
    if (QStandardPaths::findExecutable(program).isEmpty() || file.fileName().isEmpty() || !file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray own = "Name[" + QLocale::languageToCode(QLocale().language()).toLatin1() + "]=";
    QByteArray name;
    while (!file.atEnd()) {
        const QByteArray line = file.readLine().trimmed();
        if (line.startsWith(own))
            return QString::fromUtf8(line.mid(own.size()));
        if (name.isEmpty() && line.startsWith("Name="))
            name = line.mid(5);
    }
    return QString::fromUtf8(name);
}

void Phone::askWhoIsThere(const std::function<void(Who)> &then)
{
    // The same place as in home/src/family.cpp. Without it the system knows no children.
    const QString place = qEnvironmentVariable("CRUMPET_FAMILY_SOCKET", u"/run/crumpet-os-family"_s);
    if (!QFile::exists(place))
        return then(Who::Grown);
    auto *line = new QLocalSocket(this);
    const auto answer = [line, then, done = std::make_shared<bool>(false)](Who who) {
        if (std::exchange(*done, true))
            return;
        line->deleteLater();
        then(who);
    };
    connect(line, &QLocalSocket::connected, line, [line] { line->write("{\"do\":\"status\"}\n"); });
    connect(line, &QLocalSocket::readyRead, line, [line, answer] {
        if (!line->canReadLine())
            return;
        const QJsonValue who = QJsonDocument::fromJson(line->readLine()).object().value("who"_L1);
        answer(who.isUndefined() ? Who::Silence : who.toString() == "grown"_L1 ? Who::Grown : Who::Child);
    });
    connect(line, &QLocalSocket::errorOccurred, line, [answer] { answer(Who::Silence); });
    QTimer::singleShot(m_patience, line, [answer] { answer(Who::Silence); });
    line->connectToServer(place);
}

void Phone::setApp(Who who)
{
    // A button that is there may stay: the press asks again.
    if (who == Who::Silence) {
        m_again.start();
        return;
    }
    const QString name = who == Who::Grown ? nameOfIt() : QString();
    const bool grown = who == Who::Grown;
    if (name == m_app && grown == m_grown)
        return;
    m_app = name;
    m_grown = grown;
    Q_EMIT appChanged();
}

void Phone::look()
{
    askWhoIsThere([this](Who who) { setApp(who); });
}

void Phone::open(QWindow *from)
{
    if (m_opening)
        return;
    m_opening = true;
    askWhoIsThere([this, from = QPointer<QWindow>(from)](Who who) {
        setApp(who);
        if (who != Who::Grown || m_app.isEmpty() || !from) {
            m_opening = false;
            if (who == Who::Silence)
                Q_EMIT cannotOpen(m_app);
            return;
        }
        // It may be open already, behind this window. Only with a token from KWin does it come to the front then.
        auto *token = new QFutureWatcher<QString>(this);
        const auto go = [this, token, gone = std::make_shared<bool>(false)] {
            if (std::exchange(*gone, true))
                return;
            token->deleteLater();
            start(token->isFinished() && token->future().resultCount() ? token->result() : QString());
        };
        connect(token, &QFutureWatcher<QString>::finished, this, go);
        QTimer::singleShot(1000, token, go);
        token->setFuture(KWaylandExtras::xdgActivationToken(from, its));
    });
}

void Phone::start(const QString &token)
{
    // Started as the session starts apps, so that it does not end together with this one.
    QStringList words{u"--user"_s, u"--quiet"_s, u"--collect"_s, u"--slice=app.slice"_s,
        u"--unit=app-%1-%2"_s.arg(its, QUuid::createUuid().toString(QUuid::Id128))};
    if (!token.isEmpty())
        words << u"--setenv=XDG_ACTIVATION_TOKEN="_s + token;
    // The language may have been changed since the session began.
    for (const char *name : {"LANG", "LANGUAGE"})
        if (qEnvironmentVariableIsSet(name))
            words << u"--setenv="_s + QLatin1StringView(name) + u'=' + qEnvironmentVariable(name);
    auto *run = new QProcess(this);
    run->setProcessChannelMode(QProcess::ForwardedChannels);
    const auto ended = [this, run](bool well) {
        run->deleteLater();
        m_opening = false;
        if (!well)
            Q_EMIT cannotOpen(m_app);
    };
    connect(run, &QProcess::finished, this, [ended](int code, QProcess::ExitStatus how) { ended(how == QProcess::NormalExit && code == 0); });
    connect(run, &QProcess::errorOccurred, this, [ended](QProcess::ProcessError what) { if (what == QProcess::FailedToStart) ended(false); });
    run->start(u"systemd-run"_s, words << program);
}
