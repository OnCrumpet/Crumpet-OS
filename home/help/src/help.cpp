#include "help.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QSettings>
#include <QSysInfo>

using namespace Qt::StringLiterals;

static const auto home = u"io.github.oncrumpet.home"_s;

static QDBusMessage toHome(const QString &what)
{
    auto call = QDBusMessage::createMethodCall(home, u"/io/github/oncrumpet/home"_s, home, what);
    // Asking must not start anything.
    call.setAutoStartService(false);
    return call;
}

QVariantList answersFor(const QVariantList &topics, bool grown, const QStringList &now, const QString &first)
{
    QVariantList fitting, urgent;
    for (const QVariant &one : topics) {
        QVariantMap topic = one.toMap();
        QVariantList kept;
        const auto answers = topic.value(u"answers"_s).toList();
        for (const QVariant &answer : answers) {
            const auto what = answer.toMap();
            if (!grown && !what.value(u"child"_s).toBool())
                continue;
            kept << answer;
            if (now.contains(what.value(u"now"_s).toString()))
                urgent << answer;
        }
        if (kept.isEmpty())
            continue;
        topic[u"answers"_s] = kept;
        fitting << topic;
    }
    if (!urgent.isEmpty())
        fitting.prepend(QVariantMap{{u"name"_s, first}, {u"sign"_s, u"warning"_s}, {u"answers"_s, urgent}});
    return fitting;
}

bool isGrown(const QVariantMap &state, const QString &session)
{
    return state.value(u"grown"_s, session != "crumpet-bigscreen"_L1).toBool();
}

static QString firstLine(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readLine()).trimmed() : QString();
}

QVariantList aboutDevice()
{
    QVariantList list;
    const auto add = [&list](const QString &name, const QString &value) {
        if (!value.isEmpty())
            list << QVariantMap{{u"name"_s, name}, {u"value"_s, value}};
    };
    const QSettings release(u"/etc/os-release"_s, QSettings::IniFormat);
    add(Help::tr("System"), release.value(u"PRETTY_NAME"_s).toString() + u", "_s + firstLine(u"/usr/lib/crumpet-os/edition"_s));
    const QString box = u"/sys/class/dmi/id/"_s;
    // Small boards have no such place, and say it elsewhere, with an empty byte at the end.
    QString model = (firstLine(box + u"sys_vendor"_s) + u' ' + firstLine(box + u"product_name"_s)).trimmed();
    if (model.isEmpty())
        model = firstLine(u"/proc/device-tree/model"_s).remove(QChar::Null);
    add(Help::tr("Device"), model);
    add(Help::tr("Processor"), QSysInfo::currentCpuArchitecture());
    QFile memory(u"/proc/meminfo"_s);
    if (memory.open(QIODevice::ReadOnly))
        add(Help::tr("Memory"), QLocale().formattedDataSize(memory.readLine().simplified().split(' ').value(1).toLongLong() * 1024, 0));
    return list;
}

Help::Help(const QString &folder, QObject *parent)
    : QObject(parent)
    , m_session(qEnvironmentVariable("XDG_SESSION_DESKTOP"))
{
    QFile file(folder + u'/' + QLocale::languageToCode(QLocale().language()) + u".json"_s);
    if (!file.open(QIODevice::ReadOnly)) {
        file.setFileName(folder + u"/en.json"_s);
        (void)file.open(QIODevice::ReadOnly);
    }
    if (file.isOpen())
        m_topics = QJsonDocument::fromJson(file.readAll()).array().toVariantList();
    if (m_topics.isEmpty())
        qWarning() << "There are no answers in" << file.fileName();
    m_again.setSingleShot(true);
    m_again.setInterval(1000);
    connect(&m_again, &QTimer::timeout, this, &Help::look);
    look();
}

QVariantList Help::topics() const
{
    return answersFor(m_topics, grown(), m_state.value(u"now"_s).toStringList(), tr("Right now"));
}

bool Help::grown() const
{
    return isGrown(m_state, m_session);
}

bool Help::elsewhere() const
{
    return m_state.isEmpty() && m_session != "crumpet-bigscreen"_L1;
}

void Help::look()
{
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(toHome(u"State"_s), 2000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *watcher;
        // A slow home screen would leave a grown-up with what a child sees.
        if (reply.isError() && m_session == "crumpet-bigscreen"_L1)
            m_again.start();
        const QVariantMap state = reply.isError() ? QVariantMap() : reply.value();
        if (state == m_state)
            return;
        m_state = state;
        Q_EMIT changed();
    });
}

void Help::open(const QString &what)
{
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(toHome(u"Open"_s) << what, 5000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<bool> reply = *watcher;
        if (reply.isError() || !reply.value())
            Q_EMIT couldNotOpen();
    });
}
