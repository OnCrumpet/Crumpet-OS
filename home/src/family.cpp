#include "family.h"
#include "decide.h"
#include <QDBusConnection>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

static QString place()
{
    return qEnvironmentVariable("CRUMPET_FAMILY_SOCKET", u"/run/crumpet-os-family"_s);
}

/// Not only whether the socket is there: systemd takes it away when the service cannot start, and
/// then whoever has the device may be a child.
static bool kept()
{
    return QFile::exists(place()) || QFileInfo(u"/etc/systemd/system/sockets.target.wants/crumpet-os-family.socket"_s).isSymLink();
}

static QByteArray asLine(const QVariantMap &request)
{
    return QJsonDocument(QJsonObject::fromVariantMap(request)).toJson(QJsonDocument::Compact) + '\n';
}

/// The service speaks English only. What a person can bring about is said in their language.
static QString inTheirWords(const QString &why)
{
    const QHash<QString, QString> known{
        {u"A name is needed."_s, Family::tr("A name is needed.")},
        {u"The end has to be later than the start."_s, Family::tr("The end has to be later than the start.")},
        {u"This needs the PIN."_s, Family::tr("This needs the PIN.")},
        {u"That is not the PIN."_s, Family::tr("That is not the PIN.")},
        {u"There is no room for more children."_s, Family::tr("There is no room for more children.")},
        {u"This could not be kept. The storage may be full."_s, Family::tr("This could not be kept. The storage may be full.")},
    };
    return known.value(why, why);
}

Family::Family(QObject *parent)
    : QObject(parent)
    , m_works(kept())
    , m_canPin(!QStandardPaths::findExecutable(u"crumpet-os-protect"_s).isEmpty())
{
    if (!m_works)
        return;
    m_again.setInterval(10000);
    connect(&m_again, &QTimer::timeout, this, [this] {
        ask({{u"do"_s, u"status"_s}, {u"away"_s, m_away}});
    });
    // After sleep somebody else may have the remote. Before it, what was used is counted.
    QDBusConnection::systemBus().connect(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s,
                                         u"PrepareForSleep"_s, this, SLOT(sleeping(bool)));
    // Waited for, so that the grown-ups' home screen is never seen first.
    QLocalSocket first;
    first.connectToServer(place());
    if (first.waitForConnected(3000)) {
        first.write(asLine({{u"do"_s, u"status"_s}}));
        QByteArray said;
        while (!said.endsWith('\n') && first.waitForReadyRead(8000))
            said += first.readAll();
        hear(QJsonDocument::fromJson(said).object().toVariantMap());
    }
    if (m_now.isEmpty()) // Nobody is let in by a fault. It is asked again.
        m_again.start();
}

QVariant Family::child() const
{
    const auto all = children();
    for (const QVariant &one : all)
        if (one.toMap().value(u"id"_s) == who())
            return one;
    return QVariant::fromValue(nullptr);
}

void Family::setAway(bool away)
{
    if (away == m_away)
        return;
    // What was used until now, by what was true until now.
    if (m_works && !children().isEmpty())
        ask({{u"do"_s, u"status"_s}, {u"away"_s, m_away}});
    m_away = away;
    Q_EMIT awayChanged();
}

void Family::ask(const QVariantMap &request, const QJSValue &then)
{
    auto *line = new QLocalSocket(this);
    auto *said = new QByteArray;
    const auto done = [this, line, said, then](bool whole) {
        if (line->property("done").toBool())
            return;
        line->setProperty("done", true);
        const QVariantMap answer = whole ? QJsonDocument::fromJson(*said).object().toVariantMap() : QVariantMap();
        delete said;
        line->deleteLater();
        if (!answer.isEmpty())
            hear(answer);
        if (then.isCallable()) {
            const QString trouble = answer.isEmpty() ? tr("The children's profiles do not answer.") : inTheirWords(answer.value(u"error"_s).toString());
            const auto result = then.call({trouble, qjsEngine(this) ? qjsEngine(this)->toScriptValue(answer) : QJSValue()});
            if (result.isError())
                qWarning() << "After asking about the children:" << result.toString();
        }
    };
    connect(line, &QLocalSocket::connected, line, [line, request] { line->write(asLine(request)); });
    connect(line, &QLocalSocket::readyRead, this, [line, said, done] {
        *said += line->readAll();
        if (said->endsWith('\n'))
            done(true);
    });
    connect(line, &QLocalSocket::errorOccurred, this, [done] { done(false); });
    QTimer::singleShot(25000, line, [done] { done(false); });
    line->connectToServer(place());
}

void Family::choosePin(const QString &pin, const QJSValue &then)
{
    auto *process = new QProcess(this);
    const auto done = [this, process, then](const QString &trouble) {
        process->deleteLater();
        if (!trouble.isEmpty())
            then.call({trouble});
        else // Whether there is a PIN now is only known from the service.
            ask({{u"do"_s, u"status"_s}}, then);
    };
    connect(process, &QProcess::finished, this, [process, done](int code) {
        const QString why = QString::fromUtf8(process->readAllStandardError()).trimmed();
        done(code == 0 ? QString() : why.isEmpty() ? tr("The PIN could not be kept.") : why);
    });
    connect(process, &QProcess::errorOccurred, this, [done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            done(tr("This system cannot keep a PIN yet."));
    });
    process->start(u"crumpet-os-protect"_s, {u"choose"_s, u"ask"_s});
    process->write(pin.toUtf8() + '\n');
    process->closeWriteChannel();
}

void Family::hear(const QVariantMap &answer)
{
    if (!answer.contains(u"who"_s))
        return;
    QVariantMap now = answer;
    now.remove(u"error"_s);
    now.remove(u"saved"_s);
    const bool other = now != m_now;
    m_now = now;
    if (children().isEmpty())
        m_again.stop();
    else if (!m_again.isActive())
        m_again.start();
    if (other)
        Q_EMIT changed();

    const QVariantMap child = this->child().toMap();
    const QVariant left = child.value(u"left"_s);
    if (m_warnedWho != who()) {
        m_warnedWho = who();
        m_warned = 0;
    }
    if (child.isEmpty())
        return;
    const int say = decide::warnAt(left.isNull() ? -1 : left.toInt(), m_warned);
    if (say > 0)
        Q_EMIT soonOver(say);
}
