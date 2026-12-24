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
#include <QTimer>
#include <QUuid>
#include <memory>

using namespace Qt::StringLiterals;

static const QString its = u"io.github.oncrumpet.remote"_s, program = u"crumpet-remote"_s;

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

void Phone::askWhoIsThere(const std::function<void(bool grown)> &then)
{
    // The same place as in home/src/family.cpp. Without it the system knows no children.
    const QString place = qEnvironmentVariable("CRUMPET_FAMILY_SOCKET", u"/run/crumpet-os-family"_s);
    if (!QFile::exists(place))
        return then(true);
    auto *line = new QLocalSocket(this);
    const auto answer = [line, then, done = std::make_shared<bool>(false)](bool grown) {
        if (std::exchange(*done, true))
            return;
        line->deleteLater();
        then(grown);
    };
    connect(line, &QLocalSocket::connected, line, [line] { line->write("{\"do\":\"status\"}\n"); });
    connect(line, &QLocalSocket::readyRead, line, [line, answer] {
        if (line->canReadLine())
            answer(QJsonDocument::fromJson(line->readLine()).object()["who"_L1].toString() == "grown"_L1);
    });
    // No answer is no yes.
    connect(line, &QLocalSocket::errorOccurred, line, [answer] { answer(false); });
    QTimer::singleShot(8000, line, [answer] { answer(false); });
    line->connectToServer(place);
}

void Phone::setApp(bool grown)
{
    const QString name = grown ? nameOfIt() : QString();
    if (name == m_app)
        return;
    m_app = name;
    Q_EMIT appChanged();
}

void Phone::look()
{
    askWhoIsThere([this](bool grown) { setApp(grown); });
}

void Phone::open(QWindow *from)
{
    if (m_opening)
        return;
    m_opening = true;
    askWhoIsThere([this, from = QPointer<QWindow>(from)](bool grown) {
        setApp(grown);
        if (m_app.isEmpty() || !from) {
            m_opening = false;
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
