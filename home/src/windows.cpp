#include "windows.h"
#include "apps.h"
#include "decide.h"
#include "pictures.h"
#include <KWayland/Client/connection_thread.h>
#include <KWayland/Client/plasmawindowmanagement.h>
#include <KWayland/Client/registry.h>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusUnixFileDescriptor>
#include <QFile>
#include <QThreadPool>
#include <QTimer>
#include <QWindow>
#include <algorithm>
#include <ctime>
#include <unistd.h>
#include <fcntl.h>
#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace KWayland::Client;

static constexpr int removedTakes = 30000;

Windows::Windows(Apps *apps, int settles, QObject *parent)
    : QObject(parent)
    , m_settles(settles)
    , m_apps(apps)
{
    connect(apps, &Apps::changed, this, &Windows::update);
    connect(apps, &Apps::startingChanged, this, [this] {
        if (const QString id = m_apps->starting().value(u"id"_s).toString(); !id.isEmpty()) {
            m_begun << id;
            m_leftApps.removeIf([&](const auto &left) { return m_apps->showsIn(id, left.key()); }); // Somebody wants it again.
            // A launcher that is open may ask something before it starts the game.
            for (Open &open : m_all)
                if (const QString app = knownAs(open); app != id && !app.isEmpty() && m_apps->showsIn(id, app))
                    open.left.invalidate();
        }
    });
    auto *connection = ConnectionThread::fromApplication(this);
    if (!connection)
        return;
    auto *registry = new Registry(this);
    registry->create(connection);
    // KWin gives this only to programs whose entry asks for it: io.github.oncrumpet.home.desktop.
    connect(registry, &Registry::plasmaWindowManagementAnnounced, this, [this, registry](quint32 name, quint32 version) {
        m_manager = registry->createPlasmaWindowManagement(name, version, this);
        connect(m_manager, &PlasmaWindowManagement::windowCreated, this, &Windows::added);
        connect(m_manager, &PlasmaWindowManagement::activeWindowChanged, this, &Windows::activated);
        Q_EMIT changed();
    });
    registry->setup();
    connection->roundtrip();
    auto *runner = new QDBusServiceWatcher(u"org.kde.krunner"_s, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForRegistration, this);
    connect(runner, &QDBusServiceWatcher::serviceRegistered, this, &Windows::endRunner);
    m_looks.setInterval(500);
    connect(&m_looks, &QTimer::timeout, this, &Windows::lookAtMarket);
    // systemd tells about units only once somebody asked for it.
    auto bus = QDBusConnection::sessionBus();
    const auto systemd = u"org.freedesktop.systemd1"_s, at = u"/org/freedesktop/systemd1"_s, manager = u"org.freedesktop.systemd1.Manager"_s;
    bus.connect(systemd, at, manager, u"UnitNew"_s, this, SLOT(unitCame(QString)));
    bus.connect(systemd, at, manager, u"UnitRemoved"_s, this, SLOT(unitWent(QString)));
    bus.asyncCall(QDBusMessage::createMethodCall(systemd, at, manager, u"Subscribe"_s));
}

/// With a keyboard, Alt+F2 opens KRunner, which starts any program and runs any command. What it
/// draws is no window that could be closed here.
void Windows::endRunner()
{
    if (!m_grown)
        QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(u"org.kde.krunner"_s, u"/MainApplication"_s, u"org.qtproject.Qt.QCoreApplication"_s, u"quit"_s));
}

static QByteArray said(const QString &file, quint32 pid)
{
    QFile where(u"/proc/%1/%2"_s.arg(pid).arg(file));
    return where.open(QIODevice::ReadOnly) ? where.readAll() : QByteArray();
}
static QString cgroupOf(quint32 pid)
{
    return QString::fromUtf8(said(u"cgroup"_s, pid));
}

/// `by` is the number of a program, and there is none with it any more. A unit's name is not one.
static bool ended(const QString &by)
{
    bool number = false;
    by.toUInt(&number);
    return number && !QFile::exists(u"/proc/"_s + by);
}

static constexpr auto ourBrowser = "io.github.oncrumpet.browser"_L1;
static constexpr auto market = "io.github.oncrumpet.market"_L1;

QString Windows::appInFront()
{
    const Open *front = find(m_front);
    return !front ? QString() : front->app.isEmpty() ? appOf(*front) : front->app;
}

/// Crumpet Market starts apps by itself and shows nothing meanwhile, and a big one takes a minute.
void Windows::opens(const QString &app, const QString &by)
{
    // One that was told about gets its unit, also when the person has gone home since.
    if (m_opening.contains(app)) {
        m_opening[app] = by;
        return;
    }
    if (!m_grown || appInFront() != market || app == market || !windowOf(app).isEmpty() || m_apps->about(app).isEmpty())
        return;
    m_opening.insert(app, by);
    Q_EMIT opening(app);
}

/// Flatpak gives each app a unit of its own. On a slow device that takes seconds.
void Windows::unitCame(const QString &name)
{
    if (name.startsWith("app-flatpak-"_L1))
        opens(decide::appOfUnit(name), name);
}

/// So the programs that Market starts are looked at too. Our browser, for a website, has no unit at all.
void Windows::lookAtMarket()
{
    const Open *front = find(m_front);
    if (!front || !m_grown || appInFront() != market)
        return m_looks.stop();
    static const QString above = u"/sys/fs/cgroup"_s;
    QFile list(above + cgroupOf(front->pid).trimmed().section(u"::"_s, 1) + u"/cgroup.procs"_s);
    if (!list.open(QIODevice::ReadOnly))
        return m_looks.stop();
    const bool first = m_ran.isEmpty();
    QSet<QByteArray> now;
    for (const QByteArray &line : list.readAll().split('\n')) {
        if (line.isEmpty())
            continue;
        now << line;
        if (first || m_ran.contains(line))
            continue;
        QStringList command;
        if (QFile file(u"/proc/%1/cmdline"_s.arg(QString::fromLatin1(line))); file.open(QIODevice::ReadOnly))
            for (const QByteArray &part : file.readAll().split('\0'))
                command << QString::fromUtf8(part);
        // Once the unit is known, that one says when it ends. Until then the program does, or the next
        // one when somebody tries again.
        if (const QString app = decide::startedBy(command); !app.isEmpty() && (!m_opening.contains(app) || ended(m_opening.value(app))))
            opens(app, QString::fromLatin1(line));
    }
    for (const QByteArray &gone : std::as_const(m_ran))
        if (!now.contains(gone))
            unitWent(QString::fromLatin1(gone));
    m_ran = now;
}

void Windows::unitWent(const QString &name)
{
    // One that runs already without a window takes it from here, and shows one a moment later.
    const QString app = m_opening.key(name);
    if (app.isEmpty())
        return;
    // No program has this number, so a second try takes its place meanwhile.
    static const QString none = u"0"_s;
    m_opening[app] = none;
    QTimer::singleShot(5000, this, [this, app] {
        if (m_opening.value(app) == none) {
            m_opening.remove(app);
            Q_EMIT openedNothing(app);
        }
    });
}

void Windows::forgetOpening()
{
    const auto all = std::exchange(m_opening, {});
    for (auto one = all.keyBegin(); one != all.keyEnd(); ++one)
        Q_EMIT opened(*one);
}

bool Windows::atHome() const
{
    return m_front.isEmpty();
}

Windows::Open *Windows::find(const QString &id)
{
    for (Open &open : m_all)
        if (open.id == id)
            return &open;
    return nullptr;
}

void Windows::added(PlasmaWindow *window)
{
    if (window->pid() == quint32(QCoreApplication::applicationPid())) {
        m_home = window;
        return;
    }
    const QString id = QString::fromLatin1(window->uuid());
    const auto meet = [this, window, id] {
        Open *open = find(id);
        if (!open || window->skipTaskbar())
            return;
        const bool named = !open->app.isEmpty();
        open->app = m_apps->entryFor(window->appId(), cgroupOf(open->pid), said(u"cmdline"_s, open->pid));
        if (!named)
            belong(*open);
        const QString unit = appOf(*open);
        for (const QString &app : {open->app, unit})
            if (m_opening.remove(app))
                Q_EMIT opened(app);
        // It may be a question about something that is not saved, so the app is not gone yet.
        for (Open &other : m_all)
            if (other.id != id && other.gone.isValid() && other.window && (ofOneApp(*open, other) || (!unit.isEmpty() && unit == other.app)))
                other.gone.invalidate();
        refuse(id);
        update();
    };
    m_all.prepend({window, id, {}, 0, window->pid(), false, {}, false, window->title(), {}, {}, {}, {}, {}, {}});
    m_all.first().since.start();
    // It may be a question about something that is not saved. Nothing is asked again after that.
    m_behind.clear();
    connect(window, &PlasmaWindow::appIdChanged, this, meet);
    connect(window, &PlasmaWindow::titleChanged, this, [this, window, id] {
        if (Open *open = find(id); open && open->title != window->title()) {
            open->titleBefore = std::exchange(open->title, window->title());
            open->renamed.start();
        }
        update();
    });
    connect(window, &PlasmaWindow::skipTaskbarChanged, this, [this, meet] {
        meet();
        update();
        activated(); // It may be in front already.
    });
    connect(window, &PlasmaWindow::unmapped, this, [this, id] { removed(id); });
    connect(window, &QObject::destroyed, this, [this, id] { removed(id); });
    meet();
    activated();
    // Some come without asking to be in front, or before they have drawn anything. Not only the
    // app's own: some windows have a name that no app is known by.
    QTimer::singleShot(5000, window, [this, id] {
        if (const Open *open = find(id); open && leftAgo(*open) < 0 && !wasLeft(*open) && atHome() && (!m_apps->starting().isEmpty() || m_apps->isLate(open->app.isEmpty() ? appOf(*open) : open->app)))
            goTo(id);
    });
}

/// Whose a window is before anybody used it. Not simply theirs who has the device now: what a
/// grown-up left open may ask whether to save, and what they started may take its time.
void Windows::belong(Open &open)
{
    if (open.used)
        return;
    const auto *parent = open.window->parentWindow().data();
    bool known = false;
    for (const Open &other : std::as_const(m_all)) {
        if (&other == &open || !other.window || other.window->skipTaskbar())
            continue;
        // In a Flatpak many have the same number.
        const bool same = other.pid == open.pid && (other.app == open.app || other.app.isEmpty() || open.app.isEmpty());
        if (other.window != parent && !same)
            continue;
        known = true;
        if (!theirs(other)) {
            open.whose = other.whose;
            // A question about that one. Closing it would only make it come again. Any other window
            // is asked to close like the first, which may have been a picture shown while starting.
            open.refused = other.window == parent;
            return;
        }
    }
    QFile stat(u"/proc/%1/stat"_s.arg(open.pid));
    const qint64 start = stat.open(QIODevice::ReadOnly) ? decide::startOf(stat.readAll()) : 0;
    const bool theirs = known || start >= m_since || m_begun.contains(open.app) || m_begun.contains(appOf(open));
    open.whose = theirs ? m_who : QString();
}

void Windows::removed(const QString &id)
{
    const Open *open = find(id);
    if (!open)
        return;
    const QString app = open->app, from = open->from;
    const quint32 pid = open->pid;
    m_all.remove(open - m_all.constData());
    if (id == m_small) {
        m_small.clear();
        Q_EMIT smallWent();
    }
    const QString behind = m_behind.take(id);
    if (Open *one = find(behind); one && !m_behind.values().contains(behind) && one->window && m_closingSince.elapsed() < 10000)
        one->window->requestClose();
    Pictures::forget(id);
    if (m_front == id) {
        // A program may ask something before its own window was ever in front, as VLC does the first
        // time. Once answered, that window comes. In a Flatpak many have the same number.
        const auto next = std::ranges::find_if(m_all, [&](const Open &one) {
            return one.window && one.id != m_small && !one.window->isMinimized() && !one.window->skipTaskbar() && (!m_held || may(one)) && (one.id == behind || (one.app == app && (!app.isEmpty() || one.pid == pid)));
        });
        // KWin would show whatever app was under it. Closing an app leads to the one it was opened
        // from, else home.
        if (next != m_all.end()) {
            if (next->from.isEmpty())
                next->from = from;
            m_next = next->id;
            next->window->requestActivate();
        } else if (const Open *before = find(from); before && before->id != m_small && before->window && !before->window->isMinimized() && !before->window->skipTaskbar() && (!m_held || may(*before)))
            before->window->requestActivate();
        else {
            m_closed = true;
            goHome();
        }
    }
    update();
}

void Windows::activated()
{
    const auto *active = m_manager->activeWindow();
    if (!active) // Between two windows, or this program's own menu.
        return;
    QString front;
    if (active != m_home) {
        front = QString::fromLatin1(active->uuid());
        Open *open = find(front);
        if (!open || active->skipTaskbar())
            return;
        if (m_held && !may(*open)) {
            if (const QString name = nameOf(*open); !theirs(*open) && !name.isEmpty())
                Q_EMIT stillOpen(name);
            refuse(front);
            goHome();
            return;
        }
        // While it is still getting small, only what somebody has just chosen is meant for it.
        if (front == m_small && (!m_smallComes || m_apps->waits()) && smallIsCalled(*open)) {
            Q_EMIT smallWanted();
            // It is large now, and has the keys already, so KWin may say nothing more.
            open = find(front);
            if (!open)
                return;
        }
        if (front == m_small) {
            // KWin chose it because another one closed, or the app asked by itself. It goes on without the keys.
            // One that has left the screen by itself, as after Back, would come up again if it got them. KWin
            // says that only after it has given the keys to the next.
            QTimer::singleShot(100, this, [this, front] {
                const auto *active = m_manager->activeWindow();
                if (front != m_small || !active || QString::fromLatin1(active->uuid()) != front)
                    return;
                if (const Open *before = find(m_front); before && before->window && !before->window->isMinimized())
                    before->window->requestActivate();
                else
                    goHome();
            });
            return;
        }
        // Nobody asked for it, neither here nor by opening its app once more.
        if (decide::staysBehind({m_front.isEmpty(), front == m_going || front == m_next, leftAgo(*open), knownAs(*open), m_apps->starting().value(u"id"_s).toString()})) {
            goHome();
            return;
        }
        if (wasLeft(*open)) {
            const Open *before = find(m_front);
            const bool same = before && open->pid == before->pid && open->app == before->app;
            // An app that no link opens may only have finished loading, and ask for the front by itself.
            const int fresh = m_apps->canBeLedTo(open->app.isEmpty() ? appOf(*open) : open->app) ? 5000 : 60000;
            if (front != m_going && front != m_next && (m_front.isEmpty() || (!open->used && (!before || (!same && open->since.elapsed() < fresh))))) {
                // Back to the home screen, or to what was opened instead. Over that only while it is
                // new: later, something there led to it. Without `before` the front one just closed.
                if (before && before->window)
                    before->window->requestActivate();
                else
                    goHome();
                // Nobody has used it, so Back does not lead to it.
                m_all.move(open - m_all.constData(), m_all.size() - 1);
                update();
                return;
            }
            // Somebody went to it, or was led to it. The one that is in front anyway says nothing about
            // the others.
            if (front != m_front)
                m_apps->forgiveLeft();
        }
        m_next.clear();
        if (front != m_front) {
            const auto shown = [](const Open *one) { return one ? decide::Shown{one->id, one->app, one->pid, one->from} : decide::Shown(); };
            open->from = decide::cameFrom(shown(open), shown(find(m_front)), m_front.isEmpty(), front == m_going);
            m_going.clear();
        }
        if (m_held || m_grown) { // Or nobody has said who is there.
            open->whose = m_who;
            open->used = true;
        }
        // The one last used goes first.
        m_all.move(open - m_all.constData(), 0);
        open = &m_all.first();
        // It may have drawn nothing yet, for many seconds without a graphics card. On the TV the opening
        // page is under it meanwhile, instead of the home screen.
        m_apps->arrives(m_settles);
        const QString app = open->app.isEmpty() ? appOf(*open) : open->app;
        m_apps->inFrontIs(app);
        // Some windows have a name that no app is known by, and another number than their unit's.
        if (app != "io.github.oncrumpet.market"_L1)
            forgetOpening();
        else if (!m_looks.isActive()) {
            // What ended while Market was not in front is no news any more.
            m_ran.clear();
            const auto all = m_opening;
            for (const auto &[one, by] : all.asKeyValueRange())
                if (ended(by)) {
                    m_opening.remove(one);
                    Q_EMIT opened(one);
                }
            m_looks.start();
            QTimer::singleShot(0, this, &Windows::lookAtMarket); // What it runs already is nothing new.
        }
    }
    if (front == m_front)
        return;
    m_front = front;
    update();
    if (front.isEmpty()) {
        const bool closed = m_closed;
        if (!m_closed || !m_apps->mayComeBack())
            m_apps->arrived();
        m_closed = false;
        Q_EMIT cameHome(closed);
    }
}

void Windows::callBrowser(const QString &host, const QString &name)
{
    // Another player was asked about in between, and the last video in the browser is the same one. Something else may be open there.
    if (host == m_site.host)
        return;
    m_site = {host, name, m_apps->sites()};
    update();
}

QString Windows::shownAs(const Open &open, const QVariantMap &app) const
{
    if (open.app == ourBrowser && !m_site.name.isEmpty() && decide::isStillOn(m_site.host, m_site.sites != m_apps->sites(), m_apps->site()))
        return m_site.name;
    return app.value(u"name"_s, open.window->title()).toString();
}

void Windows::update()
{
    m_open.clear();
    QList<std::pair<QString, QString>> called;
    // Opened again later, it begins at its own first page.
    if (std::none_of(m_all.cbegin(), m_all.cend(), [](const Open &open) { return open.app == ourBrowser; }))
        m_site = {};
    for (const Open &open : std::as_const(m_all)) {
        if (!open.window || open.window->skipTaskbar() || (m_held && !may(open)) || open.id == m_small)
            continue;
        // Its app was just removed, and it takes a moment to close. What is still there after that shows again.
        if (open.id != m_front && open.gone.isValid() && open.gone.elapsed() < removedTakes)
            continue;
        QVariantMap about = m_apps->about(open.app);
        if (about.isEmpty())
            about = {{u"id"_s, QString()}, {u"name"_s, open.window->title()}, {u"icon"_s, open.window->appId()}, {u"colour"_s, u"#2b3242"_s}};
        about[u"name"_s] = shownAs(open, about);
        about[u"window"_s] = open.id;
        about[u"title"_s] = open.window->title();
        about[u"app"_s] = m_apps->about(open.app).value(u"name"_s).toString();
        about[u"picture"_s] = open.picture ? u"image://window/%1/%2"_s.arg(open.id).arg(open.picture) : QString();
        m_open << about;
        called.append({about[u"name"_s].toString(), open.window->title()});
    }
    const QStringList names = decide::namesOf(called);
    for (int i = 0; i < names.size(); i++) {
        QVariantMap one = m_open[i].toMap();
        one[u"name"_s] = names[i];
        m_open[i] = one;
    }
    Q_EMIT changed();
}

void Windows::hold(const QString &who, bool on, const QStringList &apps)
{
    // Until somebody has said who they are, it is still whoever had it: they may come back.
    const QString now = who.isEmpty() ? m_who : who;
    const bool grown = who == "grown"_L1;
    if (on == m_held && apps == m_may && now == m_who && grown == m_grown)
        return;
    m_grown = grown;
    if (now != m_who) {
        timespec time;
        clock_gettime(CLOCK_BOOTTIME, &time);
        const qint64 second = sysconf(_SC_CLK_TCK);
        m_since = time.tv_sec * second + time.tv_nsec * second / 1000000000;
        m_begun.clear();
        forgetOpening(); // The note about it was for who left.
        // Whatever stayed open is asked once more.
        for (Open &open : m_all)
            open.refused = false;
    }
    m_who = now;
    m_held = on;
    m_may = apps;
    if (!grown && QDBusConnection::sessionBus().interface()->isServiceRegistered(u"org.kde.krunner"_s))
        endRunner();
    QStringList all;
    for (const Open &open : std::as_const(m_all))
        all << open.id;
    for (const QString &id : std::as_const(all))
        refuse(id);
    if (const Open *front = find(m_front); on && front && !may(*front))
        goHome();
    update();
}

bool Windows::may(const Open &open) const
{
    if (!theirs(open))
        return false;
    if (decide::mayShow(open.app, {}, m_may))
        return true;
    return open.window && decide::mayShow({}, appOf(open), m_may);
}

/// Which app its program belongs to, whatever the window calls itself.
QString Windows::appOf(const Open &open) const
{
    return decide::appOfUnit(cgroupOf(open.pid));
}

/// Asked to close, not stopped: something in it may not be saved. If it stays open, nothing here
/// leads to it.
void Windows::refuse(const QString &id)
{
    Open *open = find(id);
    if (!m_held || !open || !open->window || open->window->skipTaskbar() || may(*open))
        return;
    if (open->refused && !theirs(*open))
        return; // It was asked already, and may be asking in turn.
    open->window->requestClose();
    if (std::exchange(open->refused, true))
        return;
    if (!theirs(*open))
        return;
    m_apps->arrived(); // No use in waiting for it.
    if (const QString name = nameOf(*open); !name.isEmpty())
        Q_EMIT refused(name);
}

void Windows::setSmall(const QString &window)
{
    m_small = window;
    m_smallComes = !window.isEmpty();
    update();
}

/// Whether somebody chose it: from the home screen, or in one of our apps that lead to others.
bool Windows::smallIsCalled(const Open &open)
{
    if (m_apps->waits())
        return m_apps->showsIn(m_apps->starting().value(u"id"_s).toString(), knownAs(open)) || m_apps->awaits(open.app, knownAs(open));
    static const QStringList lead{market, u"io.github.oncrumpet.files"_s, u"io.github.oncrumpet.help"_s};
    return lead.contains(appInFront());
}

QVariantMap Windows::aboutWindow(const QString &window) const
{
    const Open *open = find(window);
    if (!open || !open->window || (m_held && !may(*open)))
        return {};
    const QVariantMap app = m_apps->about(open->app);
    return {{u"window"_s, window},
            {u"id"_s, open->app},
            {u"name"_s, shownAs(*open, app)},
            {u"icon"_s, app.value(u"icon"_s, open->window->appId())}};
}

Whose Windows::whose(const QString &window) const
{
    const Open *open = find(window);
    return open ? Whose{knownAs(*open), Whose::unitOf(open->pid)} : Whose();
}

bool Windows::wasLeft(const Open &open) const
{
    const QString app = knownAs(open);
    if (!m_apps->about(app).isEmpty())
        return m_apps->wasLeft(app) && !m_apps->awaits(open.app, app);
    // Some windows have a name that no app is known by, and D-Bus gives no app a unit of its own. It
    // can also be what is starting now, and that is what somebody waits for.
    return !m_apps->waits() && m_apps->wasLeft({});
}

/// Of the app, never the window's title: that can say what somebody else was reading.
QString Windows::nameOf(const Open &open) const
{
    const QString name = m_apps->about(open.app).value(u"name"_s).toString();
    return name.isEmpty() ? m_apps->about(appOf(open)).value(u"name"_s).toString() : name;
}

qint64 Windows::leftAgo(const Open &open) const
{
    if (open.left.isValid())
        return open.left.elapsed();
    if (m_apps->awaits(open.app, knownAs(open)))
        return -1;
    const auto app = m_leftApps.constFind(knownAs(open));
    // Only what came after that. What was open before is not loading.
    return app != m_leftApps.cend() && open.since.isValid() && open.since.elapsed() <= app->elapsed() ? app->elapsed() : -1;
}

void Windows::forgetLeft(const Open &open)
{
    m_leftApps.remove(knownAs(open));
    for (Open &one : m_all)
        if (one.window && (one.id == open.id || ofOneApp(open, one)))
            one.left.invalidate();
}

QString Windows::windowOf(const QString &app) const
{
    for (const Open &open : m_all)
        if (!app.isEmpty() && open.app == app && open.window && !open.window->skipTaskbar() && (!m_held || theirs(open)))
            return open.id;
    return {};
}

void Windows::goHome()
{
    if (!m_front.isEmpty() && find(m_front))
        takePicture(m_front);
    // A big one that has just come may still be loading, and asks for the front once more when it is done.
    // Ours do not, and Cast to this TV comes to the front when a phone sends something.
    // From Files or Crumpet Market it comes all the same, since those are in front then.
    if (Open *front = find(m_front); front && front->since.isValid() && front->since.elapsed() < 120000)
        if (const QString app = knownAs(*front); !app.startsWith("io.github.oncrumpet."_L1)) {
            front->left.start();
            if (!app.isEmpty())
                m_leftApps[app].start();
        }
    if (m_home)
        m_home->requestActivate();
    else if (m_homeWindow)
        m_homeWindow->requestActivate();
}

void Windows::goTo(const QString &id)
{
    if (Open *open = find(id); open && open->window && (!m_held || may(*open))) {
        if (id == m_small) {
            Q_EMIT smallWanted(); // Which leads here again.
            return;
        }
        m_going = id;
        // KWin may show a question of the app instead.
        forgetLeft(*open);
        open->window->requestActivate();
    }
}

void Windows::close(const QString &id)
{
    m_apps->arrived(); // Closed by the person, so it is not to come back.
    askToClose(id);
}

/// A box may have another name than what it belongs to, or one that no app is known by.
bool Windows::ofOneApp(const Open &one, const Open &other) const
{
    // In a Flatpak many have the same number.
    return (one.app == other.app && (!one.app.isEmpty() || one.pid == other.pid))
        || one.window->parentWindow() == other.window || other.window->parentWindow() == one.window;
}

void Windows::closeApp(const QString &id)
{
    const Open *open = find(id);
    if (!open || !open->window)
        return;
    QStringList all{id};
    for (const Open &other : std::as_const(m_all))
        if (other.id != id && other.window && !other.window->skipTaskbar() && (!m_held || may(other)) && ofOneApp(*open, other))
            all << other.id;
    m_apps->arrived(); // Closed by the person, so it is not to come back.
    const auto before = std::exchange(m_behind, {});
    m_closingSince.start();
    for (const QString &one : std::as_const(all)) {
        const auto *window = find(one)->window.data();
        if (const auto *parent = window->parentWindow().data(); parent && all.contains(QString::fromLatin1(parent->uuid())))
            m_behind.insert(one, QString::fromLatin1(parent->uuid()));
    }
    // What has a box of its own in front does not listen, as in LibreOffice. It is asked once that is gone.
    // A box that was asked before and is still there may never go: then it is not waited for.
    QStringList later;
    for (const auto &[box, behind] : m_behind.asKeyValueRange())
        if (!before.contains(box))
            later << behind;
    for (const QString &one : std::as_const(all))
        if (!later.contains(one))
            askToClose(one, false);
    sayWhatStays(all);
}

void Windows::askToClose(const QString &id, bool say)
{
    if (Open *open = find(id); open && open->window) {
        forgetLeft(*open);
        open->window->requestClose();
    }
    if (say)
        sayWhatStays({id});
}

void Windows::sayWhatStays(const QStringList &asked)
{
    QTimer::singleShot(1500, this, [this, asked] {
        // It may have a question instead, about something that is not saved.
        const auto *active = m_manager->activeWindow();
        for (const QString &id : asked)
            if (const Open *open = find(id); open && open->window && (!m_held || may(*open)) && active && (active == open->window || active == m_home)) {
                Q_EMIT closing(m_apps->about(open->app).value(u"name"_s, open->window->title()).toString());
                return;
            }
    });
}

void Windows::closeRemoved(const QString &app, const QString &name, bool asked)
{
    QStringList all;
    const Open *front = find(m_front);
    for (const Open &open : std::as_const(m_all)) {
        if (!open.window || open.window->skipTaskbar())
            continue;
        const bool renamed = open.renamed.isValid() && open.renamed.elapsed() < 10000;
        const bool used = front && (open.id == m_front || (!decide::isWebApp(app) && ofOneApp(*front, open)));
        if (decide::closesWith(app, name, asked, {open.app, appOf(open), open.title, renamed ? open.titleBefore : QString(), used}))
            all << open.id;
    }
    // Without a word about it: a note already says that the app was removed.
    for (const QString &id : std::as_const(all)) {
        askToClose(id, false);
        if (!decide::isWebApp(app)) // That one's window is the browser's, which stays on the device.
            find(id)->gone.start();
    }
    update();
    QTimer::singleShot(removedTakes + 100, this, &Windows::update);
    // Nobody was told about it when Crumpet Market did it. It may have a question inside its own window.
    if (!asked && !decide::isWebApp(app))
        QTimer::singleShot(5000, this, [this, all, name] {
            QString stays;
            for (const QString &id : all)
                if (Open *open = find(id); open && open->window) {
                    open->gone.invalidate();
                    // One of several entries of an app goes without its name.
                    stays = name.isEmpty() ? open->title : name;
                }
            update();
            if (m_grown && !stays.isEmpty())
                Q_EMIT closing(stays);
        });
}

/// Asks KWin for a picture of the window, kept in memory only and thrown away with the window.
void Windows::takePicture(const QString &id)
{
    int ends[2];
    if (pipe2(ends, O_CLOEXEC) != 0)
        return;
    auto ask = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/org/kde/KWin/ScreenShot2"_s, u"org.kde.KWin.ScreenShot2"_s, u"CaptureWindow"_s);
    ask << id << QVariantMap() << QVariant::fromValue(QDBusUnixFileDescriptor(ends[1]));
    ::close(ends[1]);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(ask), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, id, from = ends[0]] {
        watcher->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *watcher;
        if (reply.isError()) {
            qWarning() << "No picture of the window:" << reply.error().message();
            ::close(from);
            return;
        }
        const QVariantMap how = reply.value();
        const int width = how[u"width"_s].toInt(), height = how[u"height"_s].toInt(), stride = how[u"stride"_s].toInt();
        const auto format = QImage::Format(how[u"format"_s].toInt());
        QThreadPool::globalInstance()->start([this, from, id, width, height, stride, format] {
            // An 8K screen is the largest there is a use for.
            const qint64 size = qint64(stride) * height;
            QByteArray data;
            if (width > 0 && height > 0 && size > 0 && size <= 7680ll * 4320 * 8) {
                data.resize(size);
                qint64 got = 0, now = 0;
                while (got < size && (now = ::read(from, data.data() + got, size - got)) > 0)
                    got += now;
                if (got < size)
                    data.clear();
            }
            ::close(from);
            if (data.isEmpty() || format <= QImage::Format_Invalid || format >= QImage::NImageFormats)
                return;
            const QImage small = Pictures::card(QImage(reinterpret_cast<const uchar *>(data.constData()), width, height, stride, format));
            QMetaObject::invokeMethod(this, [this, id, small] {
                if (Open *open = find(id)) {
                    Pictures::keep(id, small);
                    open->picture++;
                    update();
                }
            });
        });
    });
}
