#include "door.h"
#include <QDBusConnection>

using namespace Qt::StringLiterals;

Door::Door(std::function<bool()> grown, QObject *parent)
    : QObject(parent)
    , m_grown(std::move(grown))
{
}

void Door::open()
{
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(u"/io/github/oncrumpet/home"_s, this, QDBusConnection::ExportScriptableSlots);
    if (!bus.registerService(u"io.github.oncrumpet.home"_s))
        qWarning("Another home screen runs already, so Crumpet Help cannot ask this one");
}

QVariantMap Door::State() const
{
    const bool grown = m_grown();
    return {{u"grown"_s, grown}, {u"pages"_s, grown ? m_pages : QStringList()}, {u"now"_s, m_now}};
}

bool Door::Open(const QString &what)
{
    // An app's id has a dot in it, and a page's name has none.
    if (!m_grown() || !(m_pages.contains(what) || what.contains(u'.')))
        return false;
    Q_EMIT asked(what);
    return true;
}
