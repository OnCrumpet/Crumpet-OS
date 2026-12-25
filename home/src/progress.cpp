#include "progress.h"
#include "decide.h"
#include <QDBusConnection>

using namespace Qt::StringLiterals;

Progress::Progress(QObject *parent)
    : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    m_watcher.setConnection(bus);
    m_watcher.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString &who) {
        m_watcher.removeWatchedService(who);
        m_said.removeIf([&](const auto &one) { return one.value().who == who && (m_of.remove(one.key()), true); });
        Q_EMIT changed();
    });
    bus.connect({}, {}, u"com.canonical.Unity.LauncherEntry"_s, u"Update"_s, this, SLOT(update(QString,QVariantMap,QDBusMessage)));
}

void Progress::update(const QString &app, const QVariantMap &says, const QDBusMessage &message)
{
    if (!app.startsWith("application://"_L1) || !app.endsWith(".desktop"_L1))
        return;
    const QString id = app.sliced(14).chopped(8);
    // More than this no TV has under way. A program that makes up names must not fill the memory.
    if (!m_said.contains(id) && m_said.size() >= 50)
        return;
    Said &said = m_said[id];
    if (said.who != message.service()) {
        said = {message.service(), {}};
        if (!m_watcher.watchedServices().contains(said.who))
            m_watcher.addWatchedService(said.who);
    }
    // Only what has changed is sent, so the rest is as it was.
    for (const QString &name : {u"progress"_s, u"progress-visible"_s})
        if (says.contains(name))
            said.what[name] = says.value(name);
    const int percent = decide::percentDone(said.what);
    if (m_of.value(id, -1).toInt() == percent)
        return;
    if (percent < 0)
        m_of.remove(id);
    else
        m_of[id] = percent;
    Q_EMIT changed();
}
