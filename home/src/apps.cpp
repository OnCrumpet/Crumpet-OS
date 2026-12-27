#include "apps.h"
#include "decide.h"
#include "saves.h"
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
#include <QFileSystemWatcher>
#include <QLocale>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>
#include <QDir>
#include <QSysInfo>
#include <algorithm>
#include <functional>
#include <signal.h>

using namespace Qt::StringLiterals;

static QStringList removalOf(const KService::Ptr &app)
{
    return decide::removalOf(app->desktopEntryName(), app->entryPath(), app->property<QString>(u"X-Flatpak"_s), KShell::splitArgs(app->exec()));
}

/// Asked to end, as by the system when it turns off.
static void end(qint64 process)
{
    if (process > 1)
        kill(pid_t(process), SIGTERM);
}

/// As Live TV itself looks for one, see home/live/src/tuner.cpp.
static bool hasAerial()
{
    if (const QString folder = qEnvironmentVariable("CRUMPET_LIVE_AIR"); !folder.isEmpty())
        return QDir(folder).exists();
    return !QDir(u"/dev/dvb"_s).entryList({u"adapter*"_s}, QDir::Dirs).isEmpty();
}

Apps::Apps(bool addedEarly, QObject *parent)
    : QObject(parent)
    , m_settings(u"crumpet-home"_s, u"apps"_s)
    , m_fetch(&m_settings)
    , m_addedEarly(addedEarly)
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
    // The stick with the aerial. KDirWatch does not look into /dev.
    auto *plugs = new QFileSystemWatcher({u"/dev"_s}, this);
    const auto look = [this, plugs] {
        // This one is only there with a tuner. Looked at after it is watched, so that nothing is missed.
        if (const QString tuners = u"/dev/dvb"_s; QFile::exists(tuners) && !plugs->directories().contains(tuners))
            plugs->addPath(tuners);
        const bool before = std::exchange(m_aerial, hasAerial());
        return m_aerial != before;
    };
    look();
    connect(plugs, &QFileSystemWatcher::directoryChanged, this, [this, look] {
        if (look())
            read();
    });
    m_lookAgain.setSingleShot(true);
    m_lookAgain.setInterval(3000);
    connect(&m_lookAgain, &QTimer::timeout, this, &Apps::read);
    // An app that never shows a window should not leave the screen waiting for it.
    m_waited.setSingleShot(true);
    connect(&m_waited, &QTimer::timeout, this, [this] {
        // The first start on a slow device takes longer. As long as it runs there is hope, for five
        // minutes. Not every app says which program it is: those that D-Bus starts do not, and get two.
        const bool still = runs();
        if (++m_waits < (still ? 12 : m_process ? 0 : 5)) {
            m_waited.start();
            return;
        }
        const QString name = m_starting.value(u"name"_s).toString();
        // One that is open already hands over to that and ends. Its window came to the front then.
        const bool there = m_arrives.isActive();
        if (still && !there)
            m_late = m_starting.value(u"id"_s).toString();
        if (decide::isWebApp(m_late))
            m_late = u"io.github.oncrumpet.browser"_s;
        arrived();
        if (!there)
            Q_EMIT couldNotStart(name, {}, still);
    });
    m_waited.setInterval(25000);
    m_arrives.setSingleShot(true);
    connect(&m_arrives, &QTimer::timeout, this, [this] { arrived(); });
    connect(&m_fetch, &Fetch::changed, this, &Apps::comingChanged);
    connect(&m_fetch, &Fetch::further, this, &Apps::further);
    connect(&m_fetch, &Fetch::came, this, &Apps::came);
    connect(&m_fetch, &Fetch::couldNot, this, &Apps::couldNotAdd);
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
        {u"web"_s, !decide::isWebApp(id) ? QString() : decide::opensOurBrowser(KShell::splitArgs(app->exec())) ? u"own"_s : u"other"_s},
        {u"browser"_s, decide::isAnotherBrowser(id, app->categories())},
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
    QStringList home, others, tools, onlySites;
    auto all = KService::allServices();
    QCollator names;
    std::sort(all.begin(), all.end(), [&](const auto &a, const auto &b) { return names.compare(a->name(), b->name()) < 0; });
    for (const auto &app : std::as_const(all)) {
        if (!app->isApplication() || app->exec().isEmpty())
            continue;
        const QString id = app->desktopEntryName();
        m_ids << id;
        m_entries.insert(id, {app->name(), app->entryPath()});
        if (!app->noDisplay() && !app->icon().isEmpty() && !Pictures::hasIcon(app->icon()))
            m_iconless.insert(id);
        if (const auto name = app->property<QString>(u"StartupWMClass"_s); !name.isEmpty())
            m_classes.insert(name.toLower(), id);
        if (decide::isOnlySite(id, app->entryPath()))
            onlySites << id;
        const QString flatpak = app->property<QString>(u"X-Flatpak"_s);
        const auto whole = decide::isPart(id, app->entryPath(), flatpak) ? service(flatpak) : KService::Ptr();
        const bool part = whole && !whole->noDisplay() && whole->showOnCurrentPlatform();
        switch (decide::placeOf({id, app->entryPath(), app->noDisplay() || !app->showOnCurrentPlatform(), app->terminal(), part}, saved, m_removed)) {
        case decide::Place::Home: home << id; break;
        case decide::Place::Other: others << id; break;
        case decide::Place::Tool: tools << id; break;
        case decide::Place::Nowhere: break;
        }
    }
    // By name, a new one would push the others along.
    const QStringList came = text(u"came"_s), after = decide::asTheyCame(came, home);
    if (after != came)
        m_settings.setValue(u"came"_s, after);
    std::ranges::stable_sort(home, {}, [&](const QString &id) { return after.indexOf(id); });
    m_row = decide::arrange(saved, home, m_removed, m_addedEarly, m_aerial ? u"io.github.oncrumpet.live"_s : QString());
    const auto fill = [this](QVariantList &list, const QStringList &ids) {
        list.clear();
        // One that is being removed is gone from here at once. If that fails it comes back, with a note.
        for (const QString &id : ids)
            if (!m_leaving.contains(id) && !m_along.contains(id))
                list << about(id);
    };
    // First what is made for children.
    m_offered = onlySites + decide::forChildren(m_row + others);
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
    m_fetch.see(m_ids);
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
        } else {
            // Crumpet Market took it off, and it may still be open: a website in the browser, an app by
            // itself. An entry that is written anew, as with an update, is back at once.
            QTimer::singleShot(3000, this, [this, id] {
                const auto all = KService::allServices();
                const bool renamed = std::any_of(all.begin(), all.end(), [&](const auto &app) { return decide::wasCalled(app->template property<QString>(u"X-Flatpak-RenamedFrom"_s), id); });
                if (!renamed && !m_ids.contains(id) && m_entries.contains(id) && !QFile::exists(m_entries.value(id).path))
                    Q_EMIT gone(id, m_entries.take(id).name, false);
            });
        }
    }
}

bool Apps::tellsTheWay(const QString &id, const QString &who)
{
    const QString key = decide::isChild(who) ? u"told-%1"_s.arg(who) : u"told"_s;
    QStringList told = m_settings.value(key).toStringList();
    if (!decide::tellsTheWay(id, told))
        return false;
    m_settings.setValue(key, told << id);
    return true;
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
    // While a child is here, only a game that was just taken away from them: see takeApp() in Main.qml.
    if (!app || (m_held && !decide::mayLeave(id, app->entryPath(), m_may)) || m_leaving.contains(id))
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
    read();
}

void Apps::stays(const QString &id, int removal)
{
    if (m_leaving.value(id).removal != removal)
        return;
    m_along.removeIf([&](const auto &one) { return one.value() == id; });
    const QString name = m_leaving.take(id).name;
    read();
    Q_EMIT couldNotRemove(id, name);
}

bool Apps::canAdd() const
{
    static const bool can = !QStandardPaths::findExecutable(u"flatpak"_s).isEmpty();
    return can;
}

void Apps::add(const QString &id)
{
    if (canAdd() && (!m_held || m_may.contains(id)))
        m_fetch.add(id);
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

void Apps::forget(const QString &child)
{
    if (!m_held)
        saves::forget(child);
}

void Apps::hold(bool on, const QStringList &ids, const QString &child, bool lent)
{
    m_child = child;
    m_lent = lent;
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

QString Apps::entryFor(const QString &windowName, const QString &cgroup, const QByteArray &command) const
{
    return decide::siteOf(decide::entryOf(windowName, cgroup, m_ids, m_classes), command, m_ids);
}

void Apps::run(const KService::Ptr &app, const QList<QUrl> &urls)
{
    KJob *job;
    std::function<qint64()> pid;
    const QString home = saves::homeOf(m_child);
    if (!home.isEmpty() && decide::keepsOneForEach(app->desktopEntryName(), app->entryPath())) {
        // Not with the grown-ups' saved game instead.
        if (!QDir().mkpath(home)) {
            arrived();
            Q_EMIT couldNotStart(app->name(), tr("There is no room for what it saves."), false);
            return;
        }
        QStringList command = KIO::DesktopExecParser(*app, urls).resultingArguments();
        const QString program = command.takeFirst();
        auto *own = new KIO::CommandLauncherJob(program, command);
        own->setProcessEnvironment(saves::environmentOf(m_child, app->desktopEntryName()));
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
            if (begin == m_calledOff)
                end(pid());
            else if (waited)
                m_process = pid();
            return;
        }
        // D-Bus gives an app 25 seconds to answer. A slow one opens later all the same, so this
        // says nothing yet. What really cannot start says so at once.
        if (since.elapsed() > 20000)
            return;
        if (waited)
            arrived();
        Q_EMIT couldNotStart(name, job->errorString(), false);
    });
    job->start();
}

QString Apps::leftVideo() const
{
    return decide::leftVideoIn(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-browser/tabs.json"_s);
}

void Apps::begin(const QString &id, const QList<QUrl> &urls, const QVariantMap &as, const QString &exec)
{
    auto app = service(id);
    if (!app || !m_starting.isEmpty() || (m_held && !decide::mayStart(id, m_may, m_offered, m_lent)))
        return;
    QVariantMap starting = about(id);
    starting.insert(as);
    if (!m_sure && m_mayStart && !m_mayStart(id, starting.value(u"name"_s).toString())) {
        m_waiting = [this, id, urls, as, exec] { begin(id, urls, as, exec); };
        return;
    }
    m_starting = starting;
    m_process = m_waits = 0;
    if (id == "io.github.oncrumpet.browser"_L1 || decide::isWebApp(id)) {
        m_site = urls.isEmpty() ? QString() : urls.constFirst().toString();
        m_sites++;
    }
    inFrontIs(id);
    m_left.removeIf([&](const auto &left) { return showsIn(id, left.key()); }); // Somebody wants it again.
    m_waited.start();
    Q_EMIT startingChanged();
    if (!exec.isEmpty()) {
        app = KService::Ptr(new KService(*app)); // The other one is shared by everybody who asks for it.
        app->setExec(exec);
    }
    run(app, urls);
}

void Apps::goAhead()
{
    m_sure = true;
    if (const auto waiting = std::exchange(m_waiting, {}))
        waiting();
    m_sure = false;
}

void Apps::start(const QString &id)
{
    begin(id);
}

void Apps::startWith(const QString &id, const QString &address, const QVariantMap &as)
{
    begin(id, {QUrl(address)}, as);
}

void Apps::arrives(int milliseconds)
{
    if (!m_starting.isEmpty() && (!m_arrives.isActive() || m_arrives.remainingTime() > milliseconds))
        m_arrives.start(milliseconds);
}

bool Apps::mayComeBack()
{
    // Ours show nothing of their own first, so when their window goes, somebody closed it. Only the
    // browser may ask for the password of the keyring before.
    const QString id = m_starting.value(u"id"_s).toString();
    const bool one = id.startsWith("io.github.oncrumpet."_L1) && id != "io.github.oncrumpet.browser"_L1 && !decide::isWebApp(id);
    if (m_starting.isEmpty() || !runs() || one)
        return false;
    m_arrives.stop();
    m_ends.start();
    m_starting[u"again"_s] = true;
    Q_EMIT startingChanged();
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

void Apps::callOff()
{
    // Its window may have come in the same moment. Who pressed Back still saw the page that waits for it.
    m_arrives.stop();
    if (waits() && decide::endsWhenLeft(m_starting.value(u"id"_s).toString())) {
        if (runs())
            end(m_process);
        else if (!m_process)
            m_calledOff = m_begins;
    }
    leave();
}

bool Apps::showsIn(const QString &id, const QString &other) const
{
    if (id == other || (decide::isWebApp(id) && other == "io.github.oncrumpet.browser"_L1))
        return true;
    const auto one = service(id), its = service(other);
    return one && its && decide::startOneProgram(KShell::splitArgs(one->exec()), KShell::splitArgs(its->exec()));
}

bool Apps::awaits(const QString &name, const QString &unit) const
{
    const auto one = service(m_starting.value(u"id"_s).toString()), its = service(unit);
    return one && its && decide::mayBeFrom(KShell::splitArgs(one->exec()), name, KShell::splitArgs(its->exec()));
}

bool Apps::wasLeft(const QString &id) const
{
    for (auto left = m_left.cbegin(); left != m_left.cend(); ++left)
        if ((id.isEmpty() || left.key() == id) && left->elapsed() < 180000)
            return true;
    return false;
}

void Apps::inFrontIs(const QString &id)
{
    // What was waited for in vain stays behind this one, if it still comes. A window that no app is
    // known by can be the late one itself.
    if (const QString late = std::exchange(m_late, {}); !late.isEmpty() && late != id && service(id))
        m_left[late].start();
}

bool Apps::canBeLedTo(const QString &id) const
{
    const auto app = service(id);
    return !app || !app->mimeTypes().isEmpty();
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

void Apps::seekInMarket(const QString &words)
{
    const auto app = service(u"io.github.oncrumpet.market"_s);
    if (m_held || !app)
        return;
    // Its entry only takes addresses. What was typed stays one argument: "%" would stand for a file in such a line.
    QStringList program = KShell::splitArgs(app->exec());
    program.removeIf([](const QString &one) { return one.startsWith(u'%'); });
    begin(app->desktopEntryName(), {}, {}, KShell::joinArgs(program) + u" --search "_s + KShell::quoteArg(words).replace(u'%', u"%%"_s));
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
    save(decide::moved(m_row, id, by, m_leaving.keys() + m_along.keys()));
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
