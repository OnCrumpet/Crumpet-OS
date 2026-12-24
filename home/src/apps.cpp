#include "apps.h"
#include "decide.h"
#include "pictures.h"
#include <KConfig>
#include <KConfigGroup>
#include <KIO/ApplicationLauncherJob>
#include <KSycoca>
#include <QCollator>
#include <QLocale>
#include <QUrl>

using namespace Qt::StringLiterals;

static const auto market = u"io.github.oncrumpet.market"_s;

Apps::Apps(QObject *parent)
    : QObject(parent)
    , m_settings(u"crumpet-home"_s, u"apps"_s)
{
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, &Apps::read);
    // An app that never shows a window should not leave the screen waiting for it.
    m_waited.setSingleShot(true);
    m_waited.setInterval(25000);
    connect(&m_waited, &QTimer::timeout, this, [this] { arrived(); });
    read();
}

KService::Ptr Apps::service(const QString &id)
{
    return KService::serviceByStorageId(id + u".desktop"_s);
}

QVariantMap Apps::about(const QString &id) const
{
    const auto app = service(id);
    if (!app)
        return {};
    const QString path = app->entryPath();
    QString name = app->name(), comment = app->comment();
    // KService keeps the language that this program started in.
    if (m_otherLanguage) {
        KConfig file(path, KConfig::SimpleConfig);
        file.setLocale(QLocale().name());
        const KConfigGroup entry(&file, u"Desktop Entry"_s);
        name = entry.readEntry("Name", name);
        comment = entry.readEntry("Comment", comment);
    }
    return {
        {u"id"_s, id},
        {u"name"_s, name},
        {u"about"_s, comment.isEmpty() ? app->genericName() : comment},
        {u"icon"_s, app->icon()},
        {u"colour"_s, Pictures::colourOf(app->icon())},
        {u"flatpak"_s, path.contains("/flatpak/"_L1)},
    };
}

void Apps::read()
{
    const auto text = [this](const QString &name) { return m_settings.value(name).toStringList(); };
    const QStringList saved = text(u"row"_s);
    m_removed = text(u"removed"_s);
    m_ids.clear();
    m_classes.clear();
    QStringList home, others, tools;
    auto all = KService::allServices();
    QCollator names;
    std::sort(all.begin(), all.end(), [&](const auto &a, const auto &b) { return names.compare(a->name(), b->name()) < 0; });
    for (const auto &app : std::as_const(all)) {
        if (!app->isApplication() || app->exec().isEmpty())
            continue;
        const QString id = app->desktopEntryName();
        m_ids << id;
        if (const auto name = app->property<QString>(u"StartupWMClass"_s); !name.isEmpty())
            m_classes.insert(name.toLower(), id);
        switch (decide::placeOf({id, app->entryPath(), app->noDisplay() || !app->showOnCurrentPlatform(), app->terminal()}, saved, m_removed)) {
        case decide::Place::Home: home << id; break;
        case decide::Place::Other: others << id; break;
        case decide::Place::Tool: tools << id; break;
        case decide::Place::Nowhere: break;
        }
    }
    m_row = decide::arrange(saved, home, m_removed);
    const auto fill = [this](QVariantList &list, const QStringList &ids) {
        list.clear();
        for (const QString &id : ids)
            list << about(id);
    };
    m_offered = m_row + others;
    m_offered.removeAll(market);
    fill(m_home, m_held ? QStringList() : m_row);
    fill(m_others, m_held ? QStringList() : others);
    fill(m_tools, m_held ? QStringList() : tools);
    QStringList may;
    for (const QString &id : std::as_const(m_offered))
        if (m_may.contains(id))
            may << id;
    fill(m_allowed, may);
    Q_EMIT changed();
}

void Apps::hold(bool on, const QStringList &ids)
{
    if (on == m_held && ids == m_may)
        return;
    m_held = on;
    m_may = ids;
    read();
}

QVariantList Apps::forChildren() const
{
    QVariantList list;
    for (const QString &id : m_offered)
        list << about(id);
    return list;
}

QString Apps::entryFor(const QString &windowName) const
{
    return decide::entryFor(windowName, m_ids, m_classes);
}

void Apps::run(const KService::Ptr &app, const QList<QUrl> &urls)
{
    auto *job = new KIO::ApplicationLauncherJob(app);
    job->setUrls(urls);
    connect(job, &KJob::result, this, [this, job, name = app->name()] {
        if (!job->error())
            return;
        arrived();
        Q_EMIT couldNotStart(name, job->errorString());
    });
    job->start();
}

void Apps::start(const QString &id)
{
    const auto app = service(id);
    if (!app || !m_starting.isEmpty() || (m_held && !(m_may.contains(id) && m_offered.contains(id))))
        return;
    m_starting = about(id);
    m_waited.start();
    Q_EMIT startingChanged();
    run(app);
}

void Apps::arrived()
{
    if (m_starting.isEmpty())
        return;
    m_starting.clear();
    m_waited.stop();
    Q_EMIT startingChanged();
}

void Apps::showInMarket(const QString &id)
{
    if (m_held)
        return;
    if (const auto app = service(market); app && m_starting.isEmpty()) {
        m_starting = about(market);
        m_waited.start();
        Q_EMIT startingChanged();
        // Without "//": what follows that is a host to QUrl, and it would make "VLC" "vlc".
        run(app, {QUrl(u"appstream:"_s + id)});
    }
}

void Apps::save(const QStringList &row)
{
    m_settings.setValue(u"row"_s, row);
    m_settings.setValue(u"removed"_s, m_removed);
    m_settings.sync();
    read();
}

void Apps::move(const QString &id, int by)
{
    save(decide::moved(m_row, id, by));
}

void Apps::addToHome(const QString &id)
{
    m_removed.removeAll(id);
    save(m_row.contains(id) ? m_row : m_row + QStringList(id));
}

void Apps::removeFromHome(const QString &id)
{
    m_removed << id;
    QStringList row = m_row;
    row.removeAll(id);
    save(row);
}
