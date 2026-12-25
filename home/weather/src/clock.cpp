#include "clock.h"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSettings>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

static const QString name = u"io.github.oncrumpet.clock"_s, path = u"/io/github/oncrumpet/clock"_s;

Clock::Clock(bool starts, QObject *parent)
    : QObject(parent)
    , m_starts(starts)
{
    auto bus = QDBusConnection::sessionBus();
    auto *watcher = new QDBusServiceWatcher(name, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceRegistered, this, &Clock::ask);
    connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] { hear({}); });
    bus.connect(name, path, name, u"Changed"_s, this, SLOT(hear(QString)));
    bus.connect(name, path, name, u"GlanceChanged"_s, this, SLOT(see(QString)));
    ask();
}

QDBusMessage Clock::call(const QString &method)
{
    return QDBusMessage::createMethodCall(name, path, name, method);
}

void Clock::ask()
{
    auto state = call(u"State"_s);
    state.setAutoStartService(m_starts);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(state), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QString> reply = *watcher;
        if (!reply.isError())
            hear(reply.value());
        else if (m_starts)
            Q_EMIT couldNot();
    });
}

void Clock::tell(const QString &method, const QVariantList &what)
{
    auto message = call(method);
    message.setArguments(what);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        if (watcher->isError())
            Q_EMIT couldNot();
    });
}

void Clock::wake(const QVariantMap &alarm)
{
    tell(u"Wake"_s, {QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(alarm)).toJson(QJsonDocument::Compact))});
}

void Clock::hear(const QString &state)
{
    const auto all = QJsonDocument::fromJson(state.toUtf8());
    m_alarms = all["alarms"_L1].toArray().toVariantList();
    m_ringing = all["ringing"_L1].toArray().toVariantList();
    m_missed = all["missed"_L1].toArray().toVariantList();
    m_unsaved = all["unsaved"_L1].toBool();
    m_timers.clear();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (const auto &one : all["timers"_L1].toArray())
        m_timers << QVariantMap{{u"id"_s, one["id"_L1].toInt()}, {u"seconds"_s, one["seconds"_L1].toInt()}, {u"ends"_s, double(now + one["left"_L1].toInteger())}};
    Q_EMIT changed();
}

void Clock::see(const QString &glance)
{
    const auto now = QJsonDocument::fromJson(glance.toUtf8()).object().toVariantMap();
    if (now == m_glance)
        return;
    m_glance = now;
    Q_EMIT glanceChanged();
}

void Clock::lookOut()
{
    // Read here, so that nothing is started for who does not want it.
    const QSettings chosen(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-weather.conf"_s, QSettings::IniFormat);
    if (!chosen.value("home", false).toBool()) {
        see({});
        return;
    }
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call(u"Glance"_s)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QString> reply = *watcher;
        see(reply.isError() ? QString() : reply.value());
    });
}

QString Clock::written(const QTime &time, bool brief)
{
    const QString usual = QLocale().timeFormat(QLocale::ShortFormat);
    const bool halves = usual.contains(u"AP"_s, Qt::CaseInsensitive);
    // The home screen's own choice, in its settings.
    const QSettings home(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-home/settings.conf"_s, QSettings::IniFormat);
    const bool half = home.value("half-days", halves).toBool();
    QString format = half == halves ? usual : half ? u"h:mm AP"_s : u"HH:mm"_s;
    if (brief && half && time.minute() == 0)
        format.remove(u":mm"_s);
    return QLocale().toString(time, format);
}
