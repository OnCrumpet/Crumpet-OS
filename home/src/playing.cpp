#include "playing.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDateTime>

using namespace Qt::StringLiterals;

namespace {
constexpr auto prefix = "org.mpris.MediaPlayer2."_L1;
const QString path = u"/org/mpris/MediaPlayer2"_s, player = u"org.mpris.MediaPlayer2.Player"_s, properties = u"org.freedesktop.DBus.Properties"_s;
}

Playing::Playing(QObject *parent)
    : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    auto *watch = new QDBusServiceWatcher(u"org.mpris.MediaPlayer2*"_s, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watch, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &name, const QString &, const QString &owner) {
        if (owner.isEmpty()) {
            m_players.remove(name);
            settle();
        } else {
            look();
        }
    });
    // Whoever it is from: a player says its number there and not its name, so all are asked.
    bus.connect({}, path, properties, u"PropertiesChanged"_s, this, SLOT(look()));
    // A new film changes several things at once.
    m_soon.setSingleShot(true);
    m_soon.setInterval(120);
    connect(&m_soon, &QTimer::timeout, this, [this] {
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().interface()->asyncCall(u"ListNames"_s), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
            const QDBusPendingReply<QStringList> names = *watcher;
            watcher->deleteLater();
            for (const QString &name : names.value())
                if (name.startsWith(prefix) && name != prefix + "playerctld"_L1) // It only repeats another one.
                    ask(name);
        });
    });
    m_since.start();
    look();
}

void Playing::ask(const QString &name)
{
    const auto get = [&](const QString &interface, const std::function<void(const QVariantMap &)> &then) {
        auto call = QDBusMessage::createMethodCall(name, path, properties, u"GetAll"_s);
        call << interface;
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, then] {
            const QDBusPendingReply<QVariantMap> reply = *watcher;
            watcher->deleteLater();
            if (!reply.isError())
                then(reply.value());
        });
    };
    if (!m_players.contains(name))
        get(u"org.mpris.MediaPlayer2"_s, [this, name](const QVariantMap &says) {
            m_players[name].app = says.value(u"Identity"_s).toString();
            m_players[name].id = says.value(u"DesktopEntry"_s).toString();
            settle();
        });
    get(player, [this, name](const QVariantMap &says) {
        Player &one = m_players[name];
        const bool before = std::exchange(one.says, says).value(u"PlaybackStatus"_s) == u"Playing"_s;
        if (says.value(u"PlaybackStatus"_s) == u"Playing"_s)
            one.last = QDateTime::currentMSecsSinceEpoch();
        // What played before this program was there says nothing about which came last.
        if (!before && says.value(u"PlaybackStatus"_s) == u"Playing"_s && m_since.elapsed() > 3000)
            quieten(name);
        settle();
    });
}

/// Somebody began to play something else.
void Playing::quieten(const QString &other)
{
    for (auto one = m_players.cbegin(); one != m_players.cend(); ++one)
        if (one.key() != other && one->says.value(u"PlaybackStatus"_s) == u"Playing"_s)
            QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(one.key(), path, player, u"Pause"_s));
}

void Playing::settle()
{
    // What plays goes before what was stopped, and then the one that played last.
    const auto status = [](const Player &one) { return one.says.value(u"PlaybackStatus"_s).toString(); };
    QString best;
    for (auto one = m_players.cbegin(); one != m_players.cend(); ++one) {
        // Stopped, or never started: there is nothing to go on with.
        if (status(*one) != "Playing"_L1 && status(*one) != "Paused"_L1)
            continue;
        const auto place = [&](const Player &p) { return std::pair(status(p) == "Playing"_L1, p.last); };
        if (best.isEmpty() || place(*one) > place(m_players.value(best)))
            best = one.key();
    }
    m_name = best;
    QVariantMap now;
    if (!best.isEmpty()) {
        const Player &one = m_players[best];
        const auto about = qdbus_cast<QVariantMap>(one.says.value(u"Metadata"_s));
        now = {{u"title"_s, about.value(u"xesam:title"_s).toString().simplified()},
               {u"by"_s, about.value(u"xesam:artist"_s).toStringList().join(u", "_s).simplified()},
               {u"app"_s, one.app},
               {u"id"_s, one.id},
               {u"plays"_s, status(one) == "Playing"_L1},
               {u"next"_s, one.says.value(u"CanGoNext"_s).toBool()},
               {u"previous"_s, one.says.value(u"CanGoPrevious"_s).toBool()}};
    }
    if (now == m_now)
        return;
    m_now = now;
    Q_EMIT changed();
}

void Playing::say(const QString &what)
{
    if (!m_name.isEmpty())
        QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(m_name, path, player, what));
}
