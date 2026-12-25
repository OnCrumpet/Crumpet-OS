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
        for (const QString &app : m_from.keys(who)) {
            m_from.remove(app);
            m_of.remove(app);
        }
        Q_EMIT changed();
    });
    bus.connect({}, {}, u"com.canonical.Unity.LauncherEntry"_s, u"Update"_s, this, SLOT(update(QString,QVariantMap,QDBusMessage)));
}

void Progress::update(const QString &app, const QVariantMap &says, const QDBusMessage &message)
{
    if (!app.startsWith("application://"_L1) || !app.endsWith(".desktop"_L1))
        return;
    const QString id = app.sliced(14).chopped(8);
    const int percent = decide::percentDone(says);
    // More than this no TV has under way. A program that makes up names must not fill the memory.
    if (percent < 0 ? !m_of.contains(id) : m_of.value(id, -1).toInt() == percent || (!m_of.contains(id) && m_of.size() >= 50))
        return;
    if (percent < 0) {
        const QString who = m_from.take(id);
        m_of.remove(id);
        if (m_from.keys(who).isEmpty())
            m_watcher.removeWatchedService(who);
    } else {
        m_of[id] = percent;
        if (m_from.value(id) != message.service()) {
            m_from[id] = message.service();
            if (!m_watcher.watchedServices().contains(message.service()))
                m_watcher.addWatchedService(message.service());
        }
    }
    Q_EMIT changed();
}
