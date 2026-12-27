#include "decide.h"
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <algorithm>
#include <linux/input-event-codes.h>
#include <QSet>
#include <QUrl>
#include <QUrlQuery>
#include <QtMath>

namespace decide {

// In the order in which they stand on a new device. On a TV most people come for films and music, and bring their own by
// casting it: until that app is open no phone finds the TV, so it can be seen without going along the row.
static const QStringList own = {QStringLiteral("io.github.oncrumpet.market"), QStringLiteral("io.github.oncrumpet.browser"),
                                 QStringLiteral("io.github.oncrumpet.cast"), QStringLiteral("io.github.oncrumpet.films"),
                                 QStringLiteral("io.github.oncrumpet.radio"), QStringLiteral("io.github.oncrumpet.photos"),
                                 QStringLiteral("io.github.oncrumpet.remote"), QStringLiteral("io.github.oncrumpet.help"),
                                 QStringLiteral("io.github.oncrumpet.weather"), QStringLiteral("io.github.oncrumpet.files"),
                                 QStringLiteral("io.github.oncrumpet.movein"), QStringLiteral("io.github.oncrumpet.backup"),
                                 QStringLiteral("io.github.oncrumpet.live")};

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
    return app.part || removed.contains(app.id) ? Place::Other : Place::Home;
}

bool isPart(const QString &id, const QString &path, const QString &flatpak)
{
    return !flatpak.isEmpty() && path.contains(QLatin1String("/flatpak/")) && id.startsWith(flatpak + QLatin1Char('.'));
}

QStringList forChildren(QStringList apps)
{
    // Market adds and removes apps, the remote, casting and Move in let other devices in, Files deletes for
    // everyone, Backup can bring back what a grown-up deleted, and everything can be done in Konsole.
    // Films shows every film in the house, and knows no age limits.
    for (const char *app : {"io.github.oncrumpet.market", "io.github.oncrumpet.remote", "io.github.oncrumpet.cast", "io.github.oncrumpet.movein", "io.github.oncrumpet.files",
                             "io.github.oncrumpet.backup", "io.github.oncrumpet.films",
                             "org.kde.konsole"})
        apps.removeAll(QLatin1String(app));
    return apps;
}

bool mayStart(const QString &id, const QStringList &given, const QStringList &offered, bool lent)
{
    return id == casting ? lent : given.contains(id) && offered.contains(id);
}

static const QLatin1String web("io.github.oncrumpet.browser.app-"), webOfMarket("crumpet-web-"), only("io.github.oncrumpet.home.only.");

bool isOnlySite(const QString &id, const QString &path)
{
    return id.startsWith(only) && path.startsWith(QLatin1String("/usr/"));
}

QStringList namesOf(const QList<std::pair<QString, QString>> &windows)
{
    QStringList names;
    for (const auto &[app, title] : windows) {
        const auto same = std::count_if(windows.begin(), windows.end(), [&app = app](const auto &one) { return one.first == app; });
        names << (same > 1 && !title.trimmed().isEmpty() ? title : app);
    }
    return names;
}

QString leftVideo(const QByteArray &tabs)
{
    for (const QJsonValue &tab : QJsonDocument::fromJson(tabs).object().value(QLatin1String("tabs")).toArray()) {
        if (!tab[QLatin1String("front")].toBool())
            continue;
        const QUrl url(tab[QLatin1String("url")].toString());
        const int at = tab[QLatin1String("video")][QLatin1String("at")].toInt();
        // YouTube for TVs has its page behind the "#".
        const QString page = url.fragment(QUrl::FullyEncoded), watch = QStringLiteral("/watch?");
        if (at <= 0 || url.host() != QLatin1String("www.youtube.com") || url.path() != QLatin1String("/tv") || !page.startsWith(watch))
            return {};
        static const QRegularExpression name(QStringLiteral("\\A[A-Za-z0-9_-]{11}\\z"));
        const QString video = QUrlQuery(page.mid(watch.size())).queryItemValue(QStringLiteral("v"));
        return name.match(video).hasMatch() ? QStringLiteral("https://www.youtube.com/tv#/watch?v=%1&t=%2").arg(video).arg(at) : QString();
    }
    return {};
}

QString leftVideoIn(const QString &file)
{
    QFile tabs(file);
    if (QFileInfo(tabs).lastModified().daysTo(QDateTime::currentDateTime()) > 14 || !tabs.open(QIODevice::ReadOnly))
        return {};
    return leftVideo(tabs.read(1 << 20));
}

bool isStillOn(const QString &host, bool opened, const QString &now)
{
    const QString at = QUrl(now).host();
    return !opened || at == host || at.endsWith(u'.' + host);
}

bool isWebApp(const QString &id)
{
    return id.startsWith(web) || id.startsWith(webOfMarket);
}

bool takesWindowOf(const QString &id, const QString &open)
{
    const auto browser = [](const QString &one) { return one == QLatin1String("io.github.oncrumpet.browser") || isWebApp(one); };
    return browser(id) && browser(open);
}

bool opensOurBrowser(const QStringList &exec)
{
    return std::any_of(exec.begin(), exec.end(), [](const QString &one) {
        // An address can end in the same word.
        return one == QLatin1String("io.github.oncrumpet.browser") || (!one.contains(QLatin1String("://")) && one.section(QLatin1Char('/'), -1) == QLatin1String("crumpet-browser"));
    });
}

QString startedBy(const QStringList &command)
{
    if (command.isEmpty())
        return {};
    if (opensOurBrowser({command.first()})) {
        // Its own helpers have the same name.
        const bool helps = std::any_of(command.begin(), command.end(), [](const QString &one) { return one.startsWith(QLatin1String("--type=")); });
        return helps ? QString() : QStringLiteral("io.github.oncrumpet.browser");
    }
    if (command.first().section(QLatin1Char('/'), -1) != QLatin1String("flatpak") || command.value(1) != QLatin1String("run"))
        return {};
    const auto app = std::find_if(command.begin() + 2, command.end(), [](const QString &one) { return !one.startsWith(QLatin1Char('-')); });
    return app == command.end() ? QString() : *app;
}

static bool handed(const QStringList &command)
{
    return std::any_of(command.begin(), command.end(), [](const QString &word) { return word.contains(QLatin1String("://")); });
}

/// Also two games of one launcher.
static bool shareLauncher(const QStringList &one, const QStringList &other)
{
    if (const QString app = startedBy(one); !app.isEmpty())
        return app == startedBy(other);
    // Elsewhere one name can stand for many: wine, python. What a launcher put there hands it an address.
    if (!handed(one) && !handed(other))
        return false;
    const auto program = [](const QStringList &command) {
        const auto name = std::find_if(command.begin(), command.end(), [](const QString &word) { return word != QLatin1String("env") && !word.contains(QLatin1Char('=')); });
        return name == command.end() ? QString() : name->section(QLatin1Char('/'), -1);
    };
    const QString first = program(one);
    return !first.isEmpty() && first != QLatin1String("xdg-open") && first == program(other);
}

bool startOneProgram(const QStringList &one, const QStringList &other)
{
    return !(handed(one) && handed(other)) && shareLauncher(one, other);
}

bool mayBeFrom(const QStringList &awaited, const QString &name, const QStringList &unit)
{
    return name.isEmpty() && shareLauncher(awaited, unit);
}

bool isOnlyAnEntry(const QString &id)
{
    return id.startsWith(webOfMarket);
}

bool closesWith(const QString &app, const QString &name, bool asked, const Opened &window)
{
    // The browser does not say when it shows one of these. By now it may be another website, with
    // something half written.
    if (isOnlyAnEntry(app))
        return false;
    // Not while somebody uses it: they may have removed the website there. When it was removed from
    // here, the browser comes to the front by itself.
    if (window.front && !asked)
        return false;
    // The browser calls its window after the website in it, until that is no app any more. If it
    // showed something else it stays, whichever website it was started with.
    if (isWebApp(app))
        return window.app == QLatin1String("io.github.oncrumpet.browser") && !name.isEmpty() && (window.title == name || window.titleBefore == name);
    return window.app == app || window.unit == app;
}

bool wasCalled(const QString &renamedFrom, const QString &app)
{
    return renamedFrom.split(QLatin1Char(';')).contains(app + QLatin1String(".desktop"));
}

QStringList removalOf(const QString &id, const QString &path, const QString &flatpak, const QStringList &exec)
{
    if (isOnlyAnEntry(id)) {
        // Crumpet Market has no command for it. The entry is all there is on the device, and Market goes
        // on without it: its page for the website can still open and remove it.
        const bool opens = std::any_of(exec.begin(), exec.end(), [](const QString &one) { return one.startsWith(QLatin1String("--url=https://")); });
        if (!opens || !path.startsWith(QLatin1Char('/')) || !path.endsWith(QLatin1String("/.local/share/applications/") + id + QLatin1String(".desktop")))
            return {};
        return {QStringLiteral("rm"), QStringLiteral("--"), path};
    }
    if (id.startsWith(web)) {
        // The browser keeps the list of them, and takes its entry away itself.
        const QString which = id.sliced(web.size());
        const qsizetype at = exec.indexOf(QLatin1String("--app=") + which);
        if (at < 1 || which.isEmpty())
            return {};
        return exec.first(at) + QStringList(QLatin1String("--remove-app=") + which);
    }
    const QString app = flatpak.isEmpty() ? id : flatpak;
    if (!path.contains(QLatin1String("/flatpak/")) || app.startsWith(QLatin1Char('-')) || own.contains(id) || own.contains(app))
        return {};
    return {QStringLiteral("flatpak"), QStringLiteral("uninstall"), QStringLiteral("--noninteractive"), QStringLiteral("--assumeyes"),
            path.startsWith(QLatin1String("/var/lib/flatpak/")) ? QStringLiteral("--system") : QStringLiteral("--user"), app};
}

QStringList addingOf(const QString &id)
{
    // As Flatpak wants a name to be. It goes to a command.
    static const QRegularExpression name(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*([.][A-Za-z0-9_][A-Za-z0-9_-]*){2,}\\z"));
    if (!name.match(id).hasMatch() || id.size() > 255)
        return {};
    // Not --noninteractive: then it says nothing of how far it is.
    return {QStringLiteral("flatpak"), QStringLiteral("install"), QStringLiteral("--assumeyes"), QStringLiteral("--system"), QStringLiteral("flathub"), id};
}

int howFar(const QString &line)
{
    // "Installing 2/3… ████▌ 45%  2.3 MB/s". What a game needs comes first, each part from nothing to 100.
    static const QRegularExpression said(QStringLiteral("^\\w+(?: ([0-9]{1,3})/([0-9]{1,3}))?….* ([0-9]{1,3})%"));
    const auto found = said.match(line);
    const int part = found.captured(3).toInt(), parts = found.captured(2).isEmpty() ? 1 : found.captured(2).toInt(), at = found.captured(1).isEmpty() ? 1 : found.captured(1).toInt();
    if (!found.hasMatch() || part > 100 || at < 1 || at > parts)
        return -1;
    return ((at - 1) * 100 + part) / parts;
}

// Not every game: Steam and others like it would want an account, and all their games again.
static bool isKnownGame(const QString &id)
{
    static const QStringList games = {QStringLiteral("net.sourceforge.ExtremeTuxRacer"), QStringLiteral("net.hhoney.rota"), QStringLiteral("de.informationsanarchistik.teapot.megamichi.duckrun"),
                                      QStringLiteral("org.gottcode.CuteMaze"), QStringLiteral("org.gnome.TwentyFortyEight"), QStringLiteral("net.supertuxkart.SuperTuxKart"),
                                      QStringLiteral("org.supertuxproject.SuperTux"), QStringLiteral("com.agateau.PixelWheels"), QStringLiteral("org.kde.gcompris")};
    return games.contains(id);
}

bool keepsOneForEach(const QString &id, const QString &path)
{
    // What one person added for themselves is only found from that person's own folder.
    // Each child also has their own answers on a website: a parent chose there for how old they are.
    return isOnlySite(id, path) || (path.startsWith(QLatin1String("/var/lib/flatpak/")) && isKnownGame(id));
}

bool mayLeave(const QString &id, const QString &path, const QStringList &allowed)
{
    return keepsOneForEach(id, path) && !allowed.contains(id);
}

bool isChild(const QString &id)
{
    static const QRegularExpression child(QStringLiteral("^c[0-9]{1,9}\\z"));
    return child.match(id).hasMatch();
}

bool isWishedFor(const QString &id)
{
    static const QStringList games = {QStringLiteral("net.sourceforge.ExtremeTuxRacer"), QStringLiteral("de.informationsanarchistik.teapot.megamichi.duckrun"),
                                      QStringLiteral("org.gottcode.CuteMaze"), QStringLiteral("net.hhoney.rota"), QStringLiteral("org.gnome.TwentyFortyEight")};
    return games.contains(id);
}

QStringList asTheyCame(QStringList known, const QStringList &present)
{
    for (const QString &id : present)
        if (!own.contains(id) && !known.contains(id))
            known << id;
    return known;
}

QStringList arrange(const QStringList &saved, const QStringList &present, const QStringList &removed, bool addedEarly, const QString &wanted)
{
    QStringList row;
    for (const QString &id : saved)
        if (present.contains(id) && !removed.contains(id) && !row.contains(id))
            row << id;
    // Crumpet Market and Browser are first either way.
    QStringList fresh, came, games;
    for (const QString &id : own)
        if (present.contains(id))
            (addedEarly && own.indexOf(id) >= 2 ? came : fresh) << id;
    for (const QString &id : present)
        if (!own.contains(id))
            (addedEarly && isWishedFor(id) ? games : fresh) << id;
    fresh << came << games;
    for (const QString &id : std::as_const(fresh))
        if (!removed.contains(id) && !row.contains(id))
            row << id;
    if (row.contains(wanted) && !saved.contains(wanted)) {
        row.removeAll(wanted);
        row.insert(row.count(own[0]) + row.count(own[1]), wanted);
    }
    return row;
}

bool tellsTheWay(const QString &app, const QStringList &told)
{
    return !app.isEmpty() && !app.startsWith(QLatin1String("io.github.oncrumpet.")) && told.size() < 3 && !told.contains(app);
}

QStringList moved(QStringList row, const QString &id, int by, const QStringList &unseen)
{
    const qsizetype from = row.indexOf(id);
    qsizetype to = from + by;
    while (by && to >= 0 && to < row.size() && unseen.contains(row[to]))
        to += by;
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

QString entryOf(const QString &windowName, const QString &cgroup, const QStringList &ids, const QHash<QString, QString> &classes)
{
    const QString named = entryFor(windowName, ids, classes);
    if (!named.isEmpty())
        return named;
    // Only for these: what Crumpet Market or Steam starts is in their unit and is not them.
    const QString unit = appOfUnit(cgroup);
    return isKnownGame(unit) && ids.contains(unit) ? unit : QString();
}

QString siteOf(const QString &entry, const QByteArray &command, const QStringList &ids)
{
    if (entry != QLatin1String("io.github.oncrumpet.browser"))
        return entry;
    // What one-site gives it. The unit is no help: the browser moves into one of its own. It also writes its
    // command anew, with spaces between the words.
    static const QRegularExpression folder(QStringLiteral("(?:^|[ \\x{0}])--user-data-dir=/[^ \\x{0}]*/crumpet-only-([a-z0-9]+)(?:[ \\x{0}]|$)"));
    if (const auto match = folder.match(QString::fromUtf8(command)); match.hasMatch() && ids.contains(only + match.captured(1)))
        return only + match.captured(1);
    return entry;
}

qint64 startOf(const QByteArray &stat)
{
    // The second field is the program's name, which may hold anything, also spaces and brackets.
    return stat.mid(stat.lastIndexOf(')') + 1).simplified().split(' ').value(19).toLongLong();
}

QString appOfUnit(const QString &cgroup)
{
    QString unit;
    for (const QString &part : cgroup.trimmed().split(QLatin1Char('/')))
        if (part.startsWith(QLatin1String("app-")) && !part.endsWith(QLatin1String(".slice")))
            unit = part;
    // app-NAME@NUMBER.service, app-NAME-NUMBER.scope, and both with who started it before the name.
    if (unit.endsWith(QLatin1String(".service")))
        unit.chop(8), unit = unit.section(QLatin1Char('@'), 0, 0).mid(4);
    else if (unit.endsWith(QLatin1String(".scope")))
        unit.chop(6), unit = unit.section(QLatin1Char('-'), 0, -2).mid(4);
    else
        return {};
    // An escaped name has no "-" of its own, so what is before the last one is who started it.
    unit = unit.section(QLatin1Char('-'), -1);
    static const QRegularExpression escaped(QStringLiteral("\\\\x([0-9a-fA-F]{2})"));
    QByteArray name;
    qsizetype at = 0;
    for (auto all = escaped.globalMatch(unit); all.hasNext();) {
        const auto one = all.next();
        name += unit.mid(at, one.capturedStart() - at).toUtf8() + char(one.captured(1).toInt(nullptr, 16));
        at = one.capturedEnd();
    }
    return QString::fromUtf8(name + unit.mid(at).toUtf8());
}

bool mayShow(const QString &entry, const QString &unit, const QStringList &allowed)
{
    return allowed.contains(entry) || allowed.contains(unit);
}

QString cameFrom(const Shown &now, const Shown &before, bool fromHome, bool chosen)
{
    if (fromHome || chosen)
        return {};
    if (before.id.isEmpty()) // It closed, and led back here itself.
        return now.from;
    if (now.app != before.app || (now.app.isEmpty() && now.pid != before.pid))
        return before.id;
    // One app may change its window: a picture while it starts, a film.
    return now.from.isEmpty() ? before.from : now.from;
}

int warnAt(int left, int &warned)
{
    if (left < 0)
        return 0;
    // More time was given.
    if (warned && left > warned * 60)
        warned = 0;
    for (const int minutes : {1, 5, 10})
        if (left > 0 && left <= minutes * 60) {
            if (warned && warned <= minutes)
                return 0;
            return warned = minutes;
        }
    return 0;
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

bool onlyKnowsMouse(const QString &app)
{
    // [From knowing them, not tried: only KolourPaint was, and Tux Paint up to its title.] The quick menu has a switch
    // for every app, and what was chosen there counts more.
    using namespace Qt::StringLiterals;
    static const QSet<QString> known{
        // For children, and for drawing
        u"org.tuxpaint.Tuxpaint"_s, u"org.kde.ktuberling"_s, u"org.kde.gcompris"_s, u"org.kde.blinken"_s,
        u"org.kde.kolourpaint"_s, u"com.github.maoschanz.drawing"_s, u"org.kde.krita"_s, u"org.gimp.GIMP"_s, u"org.inkscape.Inkscape"_s,
        // Cards and tiles
        u"io.sourceforge.pysolfc.PySolFC"_s, u"org.gnome.Aisleriot"_s, u"org.gnome.Mahjongg"_s, u"org.kde.kpat"_s,
        u"org.kde.kmahjongg"_s, u"org.kde.kshisen"_s};
    return known.contains(app);
}

bool madeForDesk(const QString &app, const QStringList &categories)
{
    using namespace Qt::StringLiterals;
    if (app.isEmpty() || app.startsWith("io.github.oncrumpet."_L1) || isWebApp(app))
        return false;
    static const QSet<QString> desk{u"Office"_s, u"Graphics"_s, u"Development"_s, u"WebBrowser"_s, u"Email"_s, u"Chat"_s, u"InstantMessaging"_s};
    static const QSet<QString> sofa{u"Game"_s, u"TV"_s};
    const auto among = [&](const QSet<QString> &some) { return std::any_of(categories.cbegin(), categories.cend(), [&](const QString &one) { return some.contains(one); }); };
    return among(desk) && !among(sofa);
}

bool stopsUnderMenu(const QString &app, const QStringList &categories)
{
    static const QStringList launchers{QStringLiteral("com.valvesoftware.Steam"), QStringLiteral("steam"), QStringLiteral("net.lutris.Lutris"), QStringLiteral("com.heroicgameslauncher.hgl"),
        QStringLiteral("com.usebottles.bottles"), QStringLiteral("org.prismlauncher.PrismLauncher")};
    return categories.contains(QLatin1String("Game")) && !launchers.contains(app);
}

bool isAnotherBrowser(const QString &id, const QStringList &categories)
{
    return !id.startsWith(QLatin1String("io.github.oncrumpet.")) && !isWebApp(id) && categories.contains(QLatin1String("WebBrowser"));
}

bool knowsBack(const QStringList &categories)
{
    return categories.contains(QLatin1String("WebBrowser")) || categories.contains(QLatin1String("FileManager"));
}

bool staysBehind(const Asks &asks)
{
    using namespace Qt::StringLiterals;
    if (!asks.atHome || asks.wanted || asks.leftAgo < 0 || asks.leftAgo >= 180000)
        return false;
    // Websites all show in the browser's window.
    const bool again = !asks.starts.isEmpty() && (asks.app.isEmpty() || asks.app == asks.starts || (isWebApp(asks.starts) && asks.app == "io.github.oncrumpet.browser"_L1));
    return !again;
}

bool beginsWithPointer(const QString &app, const QStringList &categories, const QStringList &plugged)
{
    return onlyKnowsMouse(app)
        || (madeForDesk(app, categories) && !plugged.contains(QLatin1String("mouse")) && !plugged.contains(QLatin1String("keyboard")));
}

bool endsWhenLeft(const QString &app)
{
    using namespace Qt::StringLiterals;
    return app.startsWith("io.github.oncrumpet."_L1) && app != "io.github.oncrumpet.browser"_L1 && app != "io.github.oncrumpet.market"_L1 && !isWebApp(app);
}

Grip::Does Grip::down(qint64 now)
{
    if (m_since >= 0) // Two keys for OK, or a held one that repeats.
        return Nothing;
    if (m_stays) {
        m_stays = false;
        return Release;
    }
    m_since = now;
    m_moved = false;
    return Press;
}

Grip::Does Grip::up(qint64 now)
{
    if (m_since < 0)
        return Nothing;
    m_stays = !m_moved && now - m_since >= staysAfter;
    m_since = -1;
    return m_stays ? Stays : Release;
}

Grip::Does Grip::letGo()
{
    const bool held = m_since >= 0 || m_stays;
    m_since = -1;
    m_stays = false;
    return held ? Release : Nothing;
}

double pointerSpeed(qint64 held)
{
    const double far = std::clamp(held / 1200.0, 0.0, 1.0);
    return 0.08 + 0.72 * far * far;
}

double Aim::press(int way)
{
    m_run = way == m_way ? m_run + 1 : 1;
    if (m_way == -way)
        m_step = std::max(m_step / 2, least);
    else if (m_run >= m_many)
        m_step = std::min(m_step * 2, full);
    m_way = way;
    return way * m_step;
}

void Aim::clicked()
{
    m_step = m_first < full ? m_first : std::max(m_step, full / 4);
    m_way = m_run = 0;
}

void Hand::key(Key key, bool down, qint64 now)
{
    if (key == Ok) {
        // It clicks where the last press leads to, also when that is still on its way.
        run(std::exchange(m_left, {}));
        press(down ? m_grip.down(now) : m_grip.up(now));
        if (!down) {
            m_across.clicked();
            m_along.clicked();
        }
    } else if (key == Back) {
        if (m_back != down)
            m_mouse.back(m_back = down);
    } else if (!down) {
        m_arrows.remove(key);
    } else if (!m_arrows.contains(key)) {
        if (!moves())
            m_last = now;
        if (m_arrows.isEmpty())
            m_since = now;
        m_arrows.insert(key);
        if (key == Left || key == Right)
            m_left.rx() += m_across.press(key == Right ? 1 : -1);
        else
            m_left.ry() += m_along.press(key == Down ? 1 : -1);
        // Some remotes send a held key as many presses. It must not go on long after they end.
        constexpr double most = 2 * Aim::full;
        m_left = QPointF(std::clamp(m_left.x(), -most, most), std::clamp(m_left.y(), -most, most));
    }
}

QPointF Hand::way() const
{
    const auto along = [this](Key less, Key more) { return int(m_arrows.contains(more)) - int(m_arrows.contains(less)); };
    return QPointF(along(Left, Right), along(Up, Down));
}

void Hand::step(qint64 now)
{
    const double seconds = (now - m_last) / 1000.0, most = glide * seconds;
    m_last = now;
    const QPointF part(std::clamp(m_left.x(), -most, most), std::clamp(m_left.y(), -most, most));
    m_left -= part;
    const qint64 held = now - m_since - goesOn;
    run(part + (held > 0 ? way() * pointerSpeed(held) * seconds : QPointF()));
}

void Hand::run(QPointF by)
{
    if (by.isNull())
        return;
    m_grip.moved();
    m_mouse.move(by);
}

void Hand::letGo()
{
    m_arrows.clear();
    m_left = {};
    m_across = Aim();
    m_along = Aim(Aim::full / 2, 5);
    press(m_grip.letGo());
    if (m_back)
        m_mouse.back(m_back = false);
}

void Hand::press(Grip::Does does)
{
    if (does == Grip::Press || does == Grip::Release)
        m_mouse.button(does == Grip::Press);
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

Kind bluetoothKind(const QString &icon, quint16 appearance, const QStringList &services)
{
    if (icon == QLatin1String("input-gaming"))
        return Kind::Controller;
    // The upper ten bits are the family: 6 is remotes, 0x21 speakers, 0x25 what is worn on ears.
    if (appearance >> 6 == 6)
        return Kind::Remote;
    if (appearance >> 6 == 0x21 || appearance >> 6 == 0x25)
        return Kind::Sound;
    if (icon == QLatin1String("input-keyboard"))
        return Kind::Keyboard;
    if (icon == QLatin1String("input-mouse") || icon == QLatin1String("input-tablet"))
        return Kind::Mouse;
    // Phones and computers can play sound too, but nobody pairs one with a TV as a speaker.
    if (icon == QLatin1String("phone") || icon == QLatin1String("computer"))
        return Kind::Other;
    if (icon.startsWith(QLatin1String("audio-")))
        return Kind::Sound;
    const auto can = [&services](const char *service) {
        return services.contains(QLatin1String(service) + QLatin1String("-0000-1000-8000-00805f9b34fb"), Qt::CaseInsensitive);
    };
    if (can("0000110b")) // It plays what it is sent.
        return Kind::Sound;
    // It has keys, and says no more than that: most are remotes.
    return can("00001812") || can("00001124") ? Kind::Remote : Kind::Other;
}

QString signOf(Kind kind)
{
    switch (kind) {
    case Kind::Remote: return QStringLiteral("remote");
    case Kind::Controller: return QStringLiteral("controller");
    case Kind::Keyboard: return QStringLiteral("keyboard");
    case Kind::Mouse: return QStringLiteral("mouse");
    case Kind::Sound: return QStringLiteral("headphones");
    case Kind::Other: break;
    }
    return QStringLiteral("nearby");
}

Buttons buttonsOf(quint16 maker, quint16 model)
{
    const QString cross = QStringLiteral("✕"), circle = QStringLiteral("○"), lines = QStringLiteral("☰");
    switch (maker) {
    case 0x054c: // Sony
        return {cross, circle, QStringLiteral("Options"), false, false};
    case 0x057e: // Nintendo
        switch (model) {
        // Linux names these by where a button is, and A is on the right. (hid-nintendo.c)
        case 0x2007: case 0x2009: case 0x200e: case 0x2017:
            return {QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("+"), true, true};
        // The Switch 2's, by their letters.
        case 0x2066: case 0x2069:
            return {QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("+"), false, true};
        }
        return {};
    case 0x045e: // Microsoft
    case 0x28de: // Valve. Steam also hands on other controllers under this name.
        return {QStringLiteral("A"), QStringLiteral("B"), lines, false, false};
    }
    return {};
}

int buttonOfJoystick(int code)
{
    // What most of them have there, as SDL lists them.
    switch (code) {
    case BTN_THUMB2: return BTN_SOUTH; // the third
    case BTN_THUMB: return BTN_EAST;   // the second
    case BTN_BASE4: return BTN_START;  // the tenth
    }
    return 0;
}

bool JoystickAxis::counts(double far)
{
    if (m_is == Unknown)
        m_is = std::abs(far) > 0.35 ? AtEnd : Stick;
    else if (m_is == AtEnd) // A cross is back in its middle at once. A pedal goes there step by step.
        m_is = std::abs(far) < 0.1 ? Stick : Pedal;
    return m_is == Stick;
}

int batteryOf(const QString &capacity, const QString &level)
{
    bool said = false;
    const int percent = capacity.trimmed().toInt(&said);
    if (said)
        return qBound(0, percent, 100);
    static const QHash<QString, int> words{{QStringLiteral("Critical"), 5}, {QStringLiteral("Low"), 20},
        {QStringLiteral("Normal"), 50}, {QStringLiteral("High"), 75}, {QStringLiteral("Full"), 100}};
    return words.value(level.trimmed(), -1);
}

Kind batteryKind(const QString &id, const QString &model)
{
    const auto has = [&model](const char *word) { return model.contains(QLatin1String(word), Qt::CaseInsensitive); };
    if (has("keyboard"))
        return Kind::Keyboard;
    if (has("mouse"))
        return Kind::Mouse;
    if (has("remote"))
        return Kind::Remote;
    // Logitech's and Wacom's, which are for a desk. Others with a battery here are mostly controllers.
    const bool desk = id.startsWith(QLatin1String("hidpp_")) || id.startsWith(QLatin1String("wacom_"));
    return desk && !has("controller") && !has("gamepad") ? Kind::Other : Kind::Controller;
}

QString withoutYear(QString format)
{
    // First in Chinese, Japanese and Korean, with a word after it, and last everywhere else. In
    // Russian a word follows it there too.
    static const QRegularExpression first(QStringLiteral("^y+\\s*('[^']*'|[年년])?[\\s,/.-]*")), last(QStringLiteral("[\\s,،]*('[^']*'\\s*)?y+(\\s*'[^']*'\\.?)?$"));
    return format.remove(first).remove(last);
}

int volumeStep(int percent, int by)
{
    return qBound(0, percent + by, 100);
}

bool volumeSettled(int wanted, int said, int seconds)
{
    return wanted == said || seconds >= 10; // By then it has been refused, or somebody else has changed it.
}

int percentDone(const QVariantMap &says)
{
    const double done = says.value(QStringLiteral("progress")).toDouble();
    return says.value(QStringLiteral("progress-visible")).toBool() && done >= 0 && done <= 1 ? int(done * 100) : -1;
}

float musicLevel(int percent)
{
    if (percent <= 0)
        return 0;
    const double decibels = percent < 50 ? (percent - 50) * 0.5 : qMin(percent, 100) * 0.2 - 10;
    return float(qPow(10, decibels / 20));
}

QString soundFrom(const QString &output, const QString &plug, const QString &form)
{
    using namespace Qt::StringLiterals;
    if (!output.startsWith("alsa_output."_L1) || output.startsWith("alsa_output.usb-"_L1))
        return {};
    const QString all = (output + u' ' + plug + u' ' + form).toLower();
    const auto says = [&](QLatin1StringView word) { return all.contains(word); };
    if (says("hdmi"_L1) || says("displayport"_L1))
        return u"tv"_s;
    if (says("iec958"_L1) || says("spdif"_L1))
        return u"digital"_s;
    if (says("headphone"_L1) || says("headset"_L1))
        return u"headphones"_s;
    return u"speakers"_s;
}

QStringList soundWays(const QString &profile)
{
    using namespace Qt::StringLiterals;
    static const QRegularExpression way(u"^output:(analog|iec958|hdmi)\\b.*?(-extra[0-9]+)?$"_s);
    QStringList ways;
    const auto parts = profile.split(u'+');
    for (const QString &part : parts)
        if (const auto found = way.match(part); found.hasMatch())
            ways << found.captured(1) + found.captured(2);
    return ways;
}

bool soundIs(const QString &output, const QString &card, const QString &way)
{
    using namespace Qt::StringLiterals;
    if (!output.startsWith("alsa_output."_L1) || !card.startsWith("alsa_card."_L1))
        return false;
    const QString before = "alsa_output."_L1 + card.sliced(10) + u'.';
    return output.startsWith(before) && soundWays("output:"_L1 + output.sliced(before.size())) == QStringList{way};
}

QString howVideoDid(const QVariantMap &state)
{
    using namespace Qt::StringLiterals;
    if (!state.contains(u"video"_s) || state[u"broken"_s].toBool())
        return u"broken"_s;
    // It still names the filter it tried last.
    if (state[u"tooSlow"_s].toBool())
        return u"slow"_s;
    const QString filter = state[u"filter"_s].toString();
    return filter.isEmpty() ? u"waiting"_s : filter;
}

}
