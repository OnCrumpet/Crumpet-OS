#include "decide.h"

namespace decide {

static const QStringList own = {QStringLiteral("io.github.oncrumpet.market"), QStringLiteral("io.github.oncrumpet.browser")};

Place placeOf(const App &app, const QStringList &home, const QStringList &removed)
{
    // The home screens themselves, and the way to try them from another one.
    if (app.hidden || app.id.startsWith(QLatin1String("io.github.oncrumpet.home")) || app.id.startsWith(QLatin1String("io.github.oncrumpet.phone")))
        return Place::Nowhere;
    if (home.contains(app.id))
        return Place::Home;
    if (own.contains(app.id))
        return removed.contains(app.id) ? Place::Other : Place::Home;
    // /usr is the image. What people add is in /var or in their own folder.
    if (app.terminal || app.path.startsWith(QLatin1String("/usr/")))
        return Place::Tool;
    return removed.contains(app.id) ? Place::Other : Place::Home;
}

QStringList arrange(const QStringList &saved, const QStringList &present, const QStringList &removed)
{
    QStringList row;
    for (const QString &id : saved)
        if (present.contains(id) && !removed.contains(id) && !row.contains(id))
            row << id;
    // Crumpet's own go first where nothing was arranged yet.
    QStringList fresh;
    for (const QString &id : own)
        if (present.contains(id))
            fresh << id;
    fresh << present;
    for (const QString &id : std::as_const(fresh))
        if (!removed.contains(id) && !row.contains(id))
            row << id;
    return row;
}

QStringList moved(QStringList row, const QString &id, int by)
{
    const qsizetype from = row.indexOf(id), to = from + by;
    if (from >= 0 && to >= 0 && to < row.size())
        row.move(from, to);
    return row;
}

QString entryFor(const QString &windowName, const QStringList &ids, const QHash<QString, QString> &classes)
{
    if (windowName.isEmpty())
        return {};
    if (ids.contains(windowName))
        return windowName;
    const QString name = windowName.toLower();
    if (const auto found = classes.constFind(name); found != classes.constEnd())
        return *found;
    for (const QString &id : ids)
        if (id.compare(name, Qt::CaseInsensitive) == 0)
            return id;
    // "vlc" for "org.videolan.vlc", but never a mere piece of a word.
    for (const QString &id : ids)
        if (id.endsWith(QLatin1Char('.') + name, Qt::CaseInsensitive))
            return id;
    return {};
}

void HomeButton::down(qint64 now)
{
    if (m_since >= 0) // A held key repeats.
        return;
    m_since = now;
    m_told = false;
}

HomeButton::Said HomeButton::still(qint64 now)
{
    if (m_since < 0 || m_told || now - m_since < holdAfter)
        return Nothing;
    m_told = true;
    return Held;
}

HomeButton::Said HomeButton::up(qint64 now)
{
    if (m_since < 0)
        return Nothing;
    const Said said = m_told ? Nothing : now - m_since >= holdAfter ? Held : Pressed;
    m_since = -1;
    return said;
}

Join joinBy(const Wifi &wifi)
{
    // With both, the older one: some devices only manage that.
    if (wifi.psk)
        return Join::Password;
    if (wifi.sae)
        return Join::NewPassword;
    if (wifi.owe)
        return Join::Encrypted;
    return wifi.oweToo || !wifi.locked ? Join::Open : Join::Cannot;
}

int volumeStep(int percent, int by)
{
    return qBound(0, percent + by, 100);
}

}
