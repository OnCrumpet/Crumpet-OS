#include "apps.h"
#include "decide.h"
#include "pictures.h"
#include <KConfig>
#include <KConfigGroup>
#include <KShell>
#include <KDirWatch>
#include <KIO/ApplicationLauncherJob>
#include <KIO/CommandLauncherJob>
#include <KIO/DesktopExecParser>
#include <KSycoca>
#include <QCollator>
#include <QElapsedTimer>
#include <QFile>
#include <QLocale>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>
#include <QDir>
#include <QSysInfo>
#include <functional>

using namespace Qt::StringLiterals;

static QStringList removalOf(const KService::Ptr &app)
{
    return decide::removalOf(app->desktopEntryName(), app->entryPath(), app->property<QString>(u"X-Flatpak"_s), KShell::splitArgs(app->exec()));
}

Apps::Apps(QObject *parent)
    : QObject(parent)
    , m_settings(u"crumpet-home"_s, u"apps"_s)
{
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, [this] {
        m_looks = 0;
        read();
    });
    // In Plasma another program tells when an app was added. Here nothing else would look.
    m_added.setSingleShot(true);
    m_added.setInterval(1000);
    connect(&m_added, &QTimer::timeout, this, [] { KSycoca::self()->ensureCacheValid(); });
    auto *folders = new KDirWatch(this);
    for (const QString &data : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation))
        folders->addDir(data + u"/applications"_s); // also one that is not there yet
    for (const auto change : {&KDirWatch::dirty, &KDirWatch::created, &KDirWatch::deleted})
        connect(folders, change, &m_added, qOverload<>(&QTimer::start));
    m_lookAgain.setSingleShot(true);
    m_lookAgain.setInterval(3000);
    connect(&m_lookAgain, &QTimer::timeout, this, &Apps::read);
    // An app that never shows a window should not leave the screen waiting for it.
    m_waited.setSingleShot(true);
    connect(&m_waited, &QTimer::timeout, this, [this] {
        // The first start on a slow device takes longer. As long as it runs there is hope, for a while.
        // Not every app says which program it is: those that D-Bus starts do not.
        if (++m_waits < 5 && (!m_process || runs())) {
            m_waited.start();
            return;
        }
        const QString name = m_starting.value(u"name"_s).toString();
        // One that is open already hands over to that and ends. Its window came to the front then.
        const bool there = m_arrives.isActive();
        arrived();
        if (!there)
            Q_EMIT couldNotStart(name, {});
    });
    m_waited.setInterval(25000);
    m_arrives.setSingleShot(true);
    connect(&m_arrives, &QTimer::timeout, this, [this] { arrived(); });
    // What did not come before this program ended is tried again when somebody asks for it.
    m_coming = m_failed = m_settings.value(u"coming"_s).toStringList();
    m_ends.setInterval(500);
    connect(&m_ends, &QTimer::timeout, this, [this] {
        if (!runs())
            arrived();
    });
    read();
}

bool Apps::runs() const
{
    return m_process && QFile::exists(u"/proc/%1"_s.arg(m_process));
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
        {u"icon"_s, app->icon() + (m_iconless.contains(id) ? u"?%1"_s.arg(m_looks) : QString())},
        {u"colour"_s, Pictures::colourOf(app->icon())},
        {u"flatpak"_s, path.contains("/flatpak/"_L1)},
        {u"removable"_s, !removalOf(app).isEmpty()},
        {u"entryOnly"_s, decide::isOnlyAnEntry(id)},
        {u"ownPlayer"_s, decide::keepsOneForEach(id, path)},
    };
}

void Apps::read()
{
    const auto text = [this](const QString &name) { return m_settings.value(name).toStringList(); };
    const QStringList saved = text(u"row"_s);
    m_removed = text(u"removed"_s);
    const QStringList before = std::exchange(m_ids, {});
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
        if (decide::isWebApp(id))
            m_webNames.insert(id, app->name());
        if (!app->noDisplay() && !app->icon().isEmpty() && !Pictures::hasIcon(app->icon()))
            m_iconless.insert(id);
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
    m_offered = decide::forChildren(m_row + others);
    fill(m_home, m_held ? QStringList() : m_row);
    fill(m_others, m_held ? QStringList() : others);
    fill(m_tools, m_held ? QStringList() : tools);
    QStringList may;
    for (const QString &id : std::as_const(m_offered))
        if (m_may.contains(id))
            may << id;
    fill(m_allowed, may);
    // A package brings its entry and its icon one after the other.
    if (std::any_of(m_iconless.cbegin(), m_iconless.cend(), [](const QString &id) { const auto app = service(id); return app && !Pictures::hasIcon(app->icon()); }) && m_looks < 5) {
        ++m_looks;
        m_lookAgain.start();
    }
    Q_EMIT changed();
    const QStringList waited = m_coming;
    for (const QString &id : waited) {
        if (!m_ids.contains(id))
            continue;
        giveUp(id);
        Q_EMIT came(id);
    }
    lookForGone(before);
}

void Apps::lookForGone(const QStringList &before)
{
    for (const QString &id : before) {
        if (m_ids.contains(id))
            continue;
        if (m_leaving.contains(id)) {
            Q_EMIT gone(id, m_leaving.take(id).name, true);
        } else if (m_along.remove(id)) {
            Q_EMIT gone(id, {}, false);
        } else if (decide::isWebApp(id)) {
            // Its page stays open in the browser. An entry that is written anew is back at once.
            QTimer::singleShot(3000, this, [this, id] {
                if (!m_ids.contains(id) && m_webNames.contains(id))
                    Q_EMIT gone(id, m_webNames.take(id), false);
            });
        }
    }
}

QStringList Apps::siblings(const QString &id) const
{
    const auto app = service(id);
    const QString flatpak = app ? app->property<QString>(u"X-Flatpak"_s) : QString();
    QStringList list;
    if (!flatpak.isEmpty())
        for (const QString &other : m_ids)
            if (const auto one = service(other); other != id && one && one->property<QString>(u"X-Flatpak"_s) == flatpak)
                list << other;
    return list;
}

QStringList Apps::goesAlong(const QString &id) const
{
    QStringList names;
    for (const QString &other : siblings(id))
        if (!service(other)->noDisplay())
            names << about(other).value(u"name"_s).toString();
    return names;
}

void Apps::uninstall(const QString &id)
{
    const auto app = service(id);
    if (!app || m_held || m_leaving.contains(id))
        return;
    QStringList command = removalOf(app);
    if (command.isEmpty())
        return;
    const int removal = ++m_removals;
    m_leaving.insert(id, {about(id).value(u"name"_s).toString(), removal});
    for (const QString &other : siblings(id))
        m_along.insert(other, id);
    auto *process = new QProcess(this);
    process->setStandardInputFile(QProcess::nullDevice());
    process->setStandardOutputFile(QProcess::nullDevice());
    const auto ended = [this, process, id, removal](bool well) {
        if (const QByteArray said = process->readAllStandardError().trimmed(); !said.isEmpty())
            qWarning() << "Taking off" << id << "said:" << said;
        process->deleteLater();
        // Done is when its entry is gone. The browser, when it is open, is only told, and does it then.
        if (well)
            QTimer::singleShot(20000, this, [this, id, removal] { stays(id, removal); });
        else
            stays(id, removal);
    };
    connect(process, &QProcess::finished, this, [ended](int code, QProcess::ExitStatus status) { ended(status == QProcess::NormalExit && code == 0); });
    connect(process, &QProcess::errorOccurred, this, [ended](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            ended(false);
    });
    const QString program = command.takeFirst();
    process->start(program, command);
}

void Apps::stays(const QString &id, int removal)
{
    if (m_leaving.value(id).removal != removal)
        return;
    m_along.removeIf([&](const auto &one) { return one.value() == id; });
    Q_EMIT couldNotRemove(id, m_leaving.take(id).name);
}

QVariantMap Apps::coming() const
{
    QVariantMap all;
    for (const QString &id : m_coming)
        all.insert(id, m_failed.contains(id) ? u"failed"_s : u"comes"_s);
    return all;
}

bool Apps::canAdd() const
{
    static const bool can = !QStandardPaths::findExecutable(u"flatpak"_s).isEmpty();
    return can;
}

void Apps::add(const QString &id)
{
    if (!canAdd() || m_ids.contains(id) || (m_held && !m_may.contains(id)) || decide::addingOf(id).isEmpty())
        return;
    if (m_coming.contains(id) && !m_failed.contains(id))
        return;
    m_failed.removeAll(id);
    m_coming.removeAll(id);
    m_coming << id;
    m_settings.setValue(u"coming"_s, m_coming);
    Q_EMIT comingChanged();
    addNext();
}

// One after the other: Flatpak would let the second wait for the first anyway, and its time would run.
void Apps::addNext()
{
    if (m_adds)
        return;
    const QString id = m_adding = decide::nextToAdd(m_coming, m_failed + m_arriving);
    if (id.isEmpty())
        return;
    QStringList command = decide::addingOf(id);
    auto *process = m_adds = new QProcess(this);
    process->setStandardInputFile(QProcess::nullDevice());
    process->setStandardOutputFile(QProcess::nullDevice());
    const auto ended = [this, process, id](bool well) {
        if (const QByteArray said = process->readAllStandardError().trimmed(); !said.isEmpty())
            qWarning() << "Adding" << id << "said:" << said;
        process->deleteLater();
        if (m_adds != process)
            return;
        m_adds = nullptr;
        m_adding.clear();
        // It is here when its entry is, and is not fetched a second time until then.
        if (well) {
            m_arriving << id;
            QTimer::singleShot(20000, this, [this, id] {
                if (m_arriving.removeAll(id))
                    notAdded(id);
            });
        } else {
            notAdded(id);
        }
        QTimer::singleShot(0, this, &Apps::addNext);
    };
    connect(process, &QProcess::finished, this, [ended](int code, QProcess::ExitStatus status) { ended(status == QProcess::NormalExit && code == 0); });
    connect(process, &QProcess::errorOccurred, this, [ended](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            ended(false);
    });
    const QString program = command.takeFirst();
    process->start(program, command);
}

void Apps::notAdded(const QString &id)
{
    if (!m_coming.contains(id) || m_failed.contains(id) || m_adding == id)
        return;
    m_failed << id;
    Q_EMIT comingChanged();
    Q_EMIT couldNotAdd(id);
}

void Apps::giveUp(const QString &id)
{
    if (!m_coming.removeAll(id))
        return;
    m_failed.removeAll(id);
    m_arriving.removeAll(id);
    m_settings.setValue(u"coming"_s, m_coming);
    if (m_adding == id) {
        QProcess *process = std::exchange(m_adds, nullptr);
        m_adding.clear();
        // Its end is of no interest any more. Flatpak leaves nothing half done.
        process->disconnect(this);
        connect(process, &QProcess::finished, process, &QObject::deleteLater);
        if (!m_ids.contains(id))
            process->terminate();
        QTimer::singleShot(0, this, &Apps::addNext);
    }
    Q_EMIT comingChanged();
}

QString Apps::browserLock() const
{
    QFile file(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-browser/lock.json"_s);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QJsonObject lock = QJsonDocument::fromJson(file.read(4096)).object();
    if (lock.value("hash"_L1).toString().isEmpty())
        return {};
    return lock.value("homeOnly"_L1).toBool() ? u"home"_s : u"settings"_s;
}

static QString homeOf(const QString &child)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/crumpet-home/children/"_s + child;
}

void Apps::forget(const QString &child)
{
    if (!m_held && decide::isChild(child))
        QDir(homeOf(child)).removeRecursively();
}

void Apps::hold(bool on, const QStringList &ids, const QString &child, const QString &name)
{
    m_child = child;
    m_childName = name;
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
    KJob *job;
    std::function<qint64()> pid;
    const QString home = homeOf(m_child);
    // A game of a child's own: Flatpak keeps what an app saves in the home folder it is told of.
    if (decide::isChild(m_child) && decide::keepsOneForEach(app->desktopEntryName(), app->entryPath()) && QDir().mkpath(home)) {
        QStringList command = KIO::DesktopExecParser(*app, urls).resultingArguments();
        const QString program = command.takeFirst();
        auto *own = new KIO::CommandLauncherJob(program, command);
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert(u"HOME"_s, home);
        // It takes this for the name of its first player, who was called "crumpet" for everybody.
        // It reads the letters of English only, and shows question marks for others.
        if (app->desktopEntryName() == "net.supertuxkart.SuperTuxKart"_L1)
            environment.insert(u"USER"_s, m_childName.toUtf8().size() == m_childName.size() ? m_childName : u"Player"_s);
        own->setProcessEnvironment(environment);
        own->setDesktopName(app->desktopEntryName());
        own->setWorkingDirectory(home);
        job = own;
        pid = [own] { return own->pid(); };
    } else {
        auto *shared = new KIO::ApplicationLauncherJob(app);
        shared->setUrls(urls);
        job = shared;
        pid = [shared] { return shared->pid(); };
    }
    QElapsedTimer since;
    since.start();
    connect(job, &KJob::result, this, [this, job, pid, since, begin = ++m_begins, name = app->name()] {
        const bool waited = begin == m_begins && !m_starting.isEmpty();
        if (!job->error()) {
            if (waited)
                m_process = pid();
            return;
        }
        // D-Bus gives an app 25 seconds to answer. A slow one opens later all the same, so this
        // says nothing yet. What really cannot start says so at once.
        if (since.elapsed() > 20000)
            return;
        if (waited)
            arrived();
        Q_EMIT couldNotStart(name, job->errorString());
    });
    job->start();
}

void Apps::begin(const QString &id, const QList<QUrl> &urls)
{
    const auto app = service(id);
    if (!app || !m_starting.isEmpty() || (m_held && !(m_may.contains(id) && m_offered.contains(id))))
        return;
    m_starting = about(id);
    m_process = m_waits = 0;
    m_left.remove(decide::isWebApp(id) ? u"io.github.oncrumpet.browser"_s : id);
    m_waited.start();
    Q_EMIT startingChanged();
    run(app, urls);
}

void Apps::start(const QString &id)
{
    begin(id);
}

void Apps::startWith(const QString &id, const QString &address)
{
    begin(id, {QUrl(address)});
}

void Apps::arrives(int milliseconds)
{
    if (!m_starting.isEmpty() && (!m_arrives.isActive() || m_arrives.remainingTime() > milliseconds))
        m_arrives.start(milliseconds);
}

bool Apps::mayComeBack()
{
    if (m_starting.isEmpty() || !runs())
        return false;
    m_arrives.stop();
    m_ends.start();
    return true;
}

void Apps::leave()
{
    // Once its window was in front there is nothing left to hold back.
    if (waits()) {
        const QString id = m_starting.value(u"id"_s).toString();
        m_left[decide::isWebApp(id) ? u"io.github.oncrumpet.browser"_s : id].start();
    }
    arrived();
}

bool Apps::wasLeft(const QString &id) const
{
    for (auto left = m_left.cbegin(); left != m_left.cend(); ++left)
        if ((id.isEmpty() || left.key() == id) && left->elapsed() < 180000)
            return true;
    return false;
}

void Apps::arrived()
{
    if (m_starting.isEmpty())
        return;
    m_starting.clear();
    m_waited.stop();
    m_arrives.stop();
    m_ends.stop();
    Q_EMIT startingChanged();
}

void Apps::showInMarket(const QString &id)
{
    if (m_held)
        return;
    // Without "//": what follows that is a host to QUrl, and it would make "VLC" "vlc".
    begin(u"io.github.oncrumpet.market"_s, {QUrl(u"appstream:"_s + id)});
}

QString Apps::pictureOf(const QString &id) const
{
    if (id.contains(u'/'))
        return {};
    const QString arch = QSysInfo::currentCpuArchitecture() == "arm64"_L1 ? u"aarch64"_s : QSysInfo::currentCpuArchitecture();
    for (const QString &data : {u"/var/lib/flatpak"_s, QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/flatpak"_s}) {
        const QDir lists(data + u"/appstream"_s);
        const auto sources = lists.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &source : sources)
            for (const auto &size : {"128x128@2"_L1, "128x128"_L1, "64x64"_L1})
                if (const QString file = lists.filePath(source + u'/' + arch + u"/active/icons/"_s + size + u'/' + id + u".png"_s); QFile::exists(file))
                    return file;
    }
    return {};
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
