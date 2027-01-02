#include "playing.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDateTime>
#include <algorithm>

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
    if (m_players.value(name).app.isEmpty()) {
        // Before it is known whether it plays: which others stop depends on it.
        auto who = QDBusMessage::createMethodCall(u"org.freedesktop.DBus"_s, u"/org/freedesktop/DBus"_s, u"org.freedesktop.DBus"_s, u"GetConnectionUnixProcessID"_s);
        who << name;
        const QDBusReply<uint> pid = QDBusConnection::sessionBus().call(who, QDBus::Block, 1000);
        m_players[name].unit = Whose::unitOf(pid.isValid() ? pid.value() : 0);
        get(u"org.mpris.MediaPlayer2"_s, [this, name](const QVariantMap &says) {
            m_players[name].app = says.value(u"Identity"_s).toString();
            m_players[name].id = says.value(u"DesktopEntry"_s).toString();
            settle();
        });
    }
    get(player, [this, name](const QVariantMap &says) {
        Player &one = m_players[name];
        const bool before = std::exchange(one.says, says).value(u"PlaybackStatus"_s) == u"Playing"_s;
        if (says.value(u"PlaybackStatus"_s) == u"Playing"_s)
            one.last = QDateTime::currentMSecsSinceEpoch();
        // What played before this program was there says nothing about which came last.
        if (!before && says.value(u"PlaybackStatus"_s) == u"Playing"_s && m_since.elapsed() > 3000)
            quieten(name);
        m_goOn.removeIf([](const auto &one) { return one.second.hasExpired(); });
        if (before && says.value(u"PlaybackStatus"_s) == u"Paused"_s)
            if (const auto it = std::ranges::find_if(m_goOn, [&one](const auto &its) { return its.first.has(one.id, one.unit); }); it != m_goOn.end()) {
                m_goOn.erase(it);
                say(name, u"Play"_s);
            }
        settle();
    });
}

/// Somebody began to play something else.
void Playing::quieten(const QString &other)
{
    const bool small = ofSmall(m_players.value(other));
    for (auto one = m_players.cbegin(); one != m_players.cend(); ++one)
        if (one.key() != other && ofSmall(*one) == small && one->says.value(u"PlaybackStatus"_s) == u"Playing"_s)
            say(one.key(), u"Pause"_s);
}

void Playing::setSmall(const Whose &small)
{
    m_small = small;
    settle();
}

void Playing::setFront(const Whose &front)
{
    m_front = front;
    settle();
}

bool Playing::playsFor(const Whose &whose) const
{
    return std::any_of(m_players.cbegin(), m_players.cend(), [&](const Player &one) { return whose.has(one.id, one.unit) && one.says.value(u"PlaybackStatus"_s) == u"Playing"_s; });
}

void Playing::goOn(const Whose &whose)
{
    if (whose.nobody())
        return;
    rest(whose); // It is once for each.
    m_goOn.append({whose, QDeadlineTimer(5000)});
    if (!playsFor(whose))
        play(whose);
}

void Playing::play(const Whose &whose)
{
    QString last;
    for (auto one = m_players.cbegin(); one != m_players.cend(); ++one)
        if (whose.has(one->id, one->unit) && one->says.value(u"PlaybackStatus"_s) == u"Paused"_s && (last.isEmpty() || one->last > m_players.value(last).last))
            last = one.key();
    say(last, u"Play"_s);
}

void Playing::rest(const Whose &whose)
{
    m_goOn.removeIf([&whose](const auto &one) { return whose.nobody() || one.first.has(whose.app, whose.unit); });
}

void Playing::stop(const Whose &whose)
{
    rest(whose);
    for (auto one = m_players.cbegin(); one != m_players.cend(); ++one)
        if (whose.has(one->id, one->unit) && one->says.value(u"PlaybackStatus"_s) == u"Playing"_s)
            say(one.key(), u"Pause"_s);
}

void Playing::toggleSmall()
{
    say(best(true), u"PlayPause"_s);
}

void Playing::letOnly(const Whose &whose)
{
    if (!playsFor(whose))
        return;
    for (auto one = m_players.cbegin(); one != m_players.cend(); ++one)
        if (!whose.has(one->id, one->unit) && !ofSmall(*one) && one->says.value(u"PlaybackStatus"_s) == u"Playing"_s)
            say(one.key(), u"Pause"_s);
}

QString Playing::best(bool small) const
{
    // What plays goes before what was stopped, and then the one that played last.
    const auto status = [](const Player &one) { return one.says.value(u"PlaybackStatus"_s).toString(); };
    const auto place = [&](const Player &one) { return std::pair(status(one) == "Playing"_L1, one.last); };
    QString best;
    for (auto one = m_players.cbegin(); one != m_players.cend(); ++one) {
        // Stopped, or never started: there is nothing to go on with.
        if (ofSmall(*one) != small || (status(*one) != "Playing"_L1 && status(*one) != "Paused"_L1))
            continue;
        if (best.isEmpty() || place(*one) > place(m_players.value(best)))
            best = one.key();
    }
    return best;
}

QVariantMap Playing::about(const QString &name) const
{
    if (name.isEmpty())
        return {};
    const Player one = m_players.value(name);
    const auto about = qdbus_cast<QVariantMap>(one.says.value(u"Metadata"_s));
    return {{u"title"_s, about.value(u"xesam:title"_s).toString().simplified()},
            {u"by"_s, about.value(u"xesam:artist"_s).toStringList().join(u", "_s).simplified()},
            {u"app"_s, one.app},
            {u"id"_s, one.id},
            {u"plays"_s, one.says.value(u"PlaybackStatus"_s) == u"Playing"_s},
            {u"next"_s, one.says.value(u"CanGoNext"_s).toBool()},
            {u"previous"_s, one.says.value(u"CanGoPrevious"_s).toBool()}};
}

void Playing::settle()
{
    m_name = best(false);
    const QVariantMap now = about(m_name), small = about(best(true));
    const bool any = now.value(u"plays"_s).toBool() || small.value(u"plays"_s).toBool(), inFront = playsFor(m_front);
    if (now == m_now && small == m_smallNow && any == m_any && inFront == m_inFront)
        return;
    m_now = now;
    m_smallNow = small;
    m_any = any;
    m_inFront = inFront;
    Q_EMIT changed();
}

void Playing::say(const QString &name, const QString &what)
{
    if (name.isEmpty())
        return;
    // Somebody stops it, so it is not to go on.
    if (const Player its = m_players.value(name); what != u"Play"_s)
        m_goOn.removeIf([&its](const auto &one) { return one.first.has(its.id, its.unit); });
    QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(name, path, player, what));
}
