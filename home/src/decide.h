// What is decided without a screen, an app or a device to ask, so that it can be tested alone.
#pragma once
#include <QHash>
#include <QPointF>
#include <QSet>
#include <QStringList>
#include <QVariantMap>

namespace decide {

/// Where an app is shown.
enum class Place { Home, Other, Tool, Nowhere };

struct App {
    QString id;       ///< its entry's name, without ".desktop"
    QString path;     ///< where the entry is
    bool hidden = false;   ///< the entry asks not to be shown
    bool terminal = false; ///< it needs a terminal, so a keyboard
    bool part = false;     ///< one of several of the same package, and that has one for all of them, see isPart()
};

/// What came with the system besides Crumpet's own apps are tools: a file manager's helper, a
/// viewer of D-Bus. Nobody chose them, so they are kept apart from what people installed.
Place placeOf(const App &app, const QStringList &home, const QStringList &removed);

/// LibreOffice has a tile that leads to all it can do, and six more. Those would push everything else out of sight.
/// What an app made for somebody, such as a website in a browser, has the same kind of name, but is not in the package.
bool isPart(const QString &id, const QString &path, const QString &flatpak);

/// The apps that a parent can choose for a child at all.
QStringList forChildren(QStringList apps);

/// Whether a child can start the app: what was `given` to them and is `offered` to children at all, or
/// casting for as long as a grown-up lets a phone show something (`lent`).
bool mayStart(const QString &id, const QStringList &given, const QStringList &offered, bool lent);
inline constexpr QLatin1String casting("io.github.oncrumpet.cast");

/// The command that takes an app off this device, or nothing if that is not to be done from the home
/// screen: for what came with the system, and for Crumpet Market and Crumpet Browser, without which
/// nothing could be added again. `flatpak` is the app's name there, `exec` how its entry starts it.
QStringList removalOf(const QString &id, const QString &path, const QString &flatpak, const QStringList &exec);
/// The command that adds an app from Flathub, or nothing if this can be no name of one.
QStringList addingOf(const QString &id);
/// How much of it is here, in percent, by a line that Flatpak says in English. -1 if it says something else.
int howFar(const QString &line);
/// Whether each child has a player of their own in this game, or their own answers on this website, instead
/// of one for everybody.
bool keepsOneForEach(const QString &id, const QString &path);
/// Whether this app can be removed from the device while a child who may open `allowed` has it: only one of
/// those games, once it is not theirs any more.
bool mayLeave(const QString &id, const QString &path, const QStringList &allowed);
/// Whether this is how the service names a child: it becomes the name of a folder.
bool isChild(const QString &id);

/// The video on YouTube that Crumpet Browser says was in front when it closed, as an address that starts at that second, or nothing.
/// `tabs` is its file tabs.json (its src/shared/tabs.ts, from version 0.6.1). Private pages are never in there.
QString leftVideo(const QByteArray &tabs);
/// The same from the file itself. After two weeks nobody expects the video any more.
QString leftVideoIn(const QString &file);

/// Whether the browser is still where a video of `host` was: `opened`: something was opened in it from the home
/// screen since, `now` the last address, or nothing for its own first page.
bool isStillOn(const QString &host, bool opened, const QString &now);

/// What to call the windows that are open: by their app, and those of one app by their own titles,
/// where they have one. Each is {name of the app, title}.
QStringList namesOf(const QList<std::pair<QString, QString>> &windows);

/// Whether this is one of our entries for children that open one website and nothing else (session/one-site).
bool isOnlySite(const QString &id, const QString &path);
/// A website that Crumpet Browser or Crumpet Market put among the apps. They all show in the browser's own window.
bool isWebApp(const QString &id);
/// Whether opening `id` shows it in the window that shows `open` now: the browser has one, also for websites with a tile.
bool takesWindowOf(const QString &id, const QString &open);
/// Whether it starts Crumpet Browser, whose parental lock then counts. Crumpet Market also makes entries for others.
bool opensOurBrowser(const QStringList &exec);
/// Which app a program with this command line opens, or an empty text: of Flatpak and of our browser.
QString startedBy(const QStringList &command);
/// Whether both command lines start one program, as a games launcher and a game that it put among the apps.
/// Not two games of one launcher.
bool startOneProgram(const QStringList &one, const QStringList &other);
/// Whether a new window may be what somebody waits for, although it runs under another app: a launcher and
/// all its games run in the unit of the one that was started first. `name`: the app that the window names
/// itself, or empty. `awaited` and `unit`: the command lines of the awaited app and of the one with the unit.
bool mayBeFrom(const QStringList &awaited, const QString &name, const QStringList &unit);
/// One that Crumpet Market put there. The browser knows nothing of it, so what is open or signed in
/// stays, and Market lists it until it is removed there too.
bool isOnlyAnEntry(const QString &id);

/// An open window, for closesWith().
struct Opened {
    QString app;           ///< the one that it names itself, or empty
    QString unit;          ///< the one that its program was started as
    QString title;
    QString titleBefore;   ///< where it had another one until a moment ago
    bool front = false;    ///< somebody uses it, or another window of its app
};
/// Whether a window is asked to close when `app`, called `name`, is no longer on this device. `asked`: it was
/// removed from the home screen, which is in front then.
bool closesWith(const QString &app, const QString &name, bool asked, const Opened &window);
/// Whether a desktop entry, by what it says under X-Flatpak-RenamedFrom, is `app` with another id. An update
/// can give it one.
bool wasCalled(const QString &renamedFrom, const QString &app);

/// Whether children can wish for this game before it is on the device: those in ui/Games.qml.
bool isWishedFor(const QString &id);

/// The apps that somebody added, in the order in which they came: `known` from before, then those that are new. One
/// that is gone keeps its place, since an update takes an app away for a moment.
QStringList asTheyCame(QStringList known, const QStringList &present);

/// The order of the home row: what the person arranged, then what is new. With `addedEarly`, what
/// somebody added stands before most of what came with the system. The games that children can wish
/// for are for them, and last. `wanted`: what something plugged in is for, such as Live TV for a tuner. Until the
/// person arranged it, it stands third, after Crumpet Market and Browser.
QStringList arrange(const QStringList &saved, const QStringList &present, const QStringList &removed, bool addedEarly, const QString &wanted = {});

/// Whether to say how to leave an app that has just opened. Back does nothing in many that were not
/// made for a TV, and nothing here can see that. After three apps it is known.
bool tellsTheWay(const QString &app, const QStringList &told);

/// Moves one app `by` places in the row, past those that are not seen. The same list when it is at
/// the end already.
QStringList moved(QStringList row, const QString &id, int by, const QStringList &unseen = {});

/// Which entry a window belongs to. Programs are careless with this name: some give their
/// class, some another case.
QString entryFor(const QString &windowName, const QStringList &ids, const QHash<QString, QString> &classes);
/// The same, and for a window with a name of its own the free game whose program it belongs to: Extreme Tux
/// Racer and ROTA name neither their entry nor themselves in a way that leads there.
QString entryOf(const QString &windowName, const QString &cgroup, const QStringList &ids, const QHash<QString, QString> &classes);
/// The website for children (isOnlySite) that a window of Crumpet Browser belongs to, which calls itself like
/// any other, or `entry` as it is. `command` is /proc/<number>/cmdline.
QString siteOf(const QString &entry, const QByteArray &command, const QStringList &ids);

/// The app a program belongs to, from its line in /proc/PID/cgroup: KDE, Flatpak and systemd each
/// give an app a unit of its own, with the app's name in it. Empty if it is no app's.
QString appOfUnit(const QString &cgroup);

/// When a program started, in ticks since the device did, from /proc/PID/stat. 0 if that cannot be
/// told, as if it had always been there.
qint64 startOf(const QByteArray &stat);

/// Whether a window may be seen while a child is there. A game that Steam started has a window
/// of a name that nobody knows, so what the program belongs to counts too.
bool mayShow(const QString &entry, const QString &unit, const QStringList &allowed);

/// A window that comes to the front, or was there before it.
struct Shown {
    QString id, app; ///< `app` is "" for a program that has no entry
    quint32 pid = 0;
    QString from; ///< the window of another app that led to it, "" if it was the home screen
};
/// Which window leads back when `now` closes. `before` has no id if it is closed by now.
/// `chosen`: the person picked `now` on the home screen or in its menu.
QString cameFrom(const Shown &now, const Shown &before, bool fromHome, bool chosen);

/// The minutes to warn a child of, or 0, with so many seconds left (below 0: no end). `warned` is
/// kept between calls, and starts at 0.
int warnAt(int left, int &warned);

/// A press of Home is short or held. Told what happened and when, in milliseconds.
class HomeButton
{
public:
    enum Said { Nothing, Pressed, Held };
    static constexpr int holdAfter = 500;
    void down(qint64 now);
    /// Called while it is down.
    Said still(qint64 now);
    Said up(qint64 now);
    void forget() { m_since = -1; }
    bool isDown() const { return m_since >= 0; }

private:
    qint64 m_since = -1;
    bool m_told = false;
};

/// Whether an app is known to need a mouse. Hardly any says so itself: of the 4901 on Flathub on
/// 25 December 2026, five name a pointer and neither keys nor a controller.
bool onlyKnowsMouse(const QString &app);
/// Whether an app was most likely made for a desk, by the categories in its entry: offices, drawing, other
/// browsers.
bool madeForDesk(const QString &app, const QStringList &categories);
/// Whether a game under the quick menu may lose the keyboard, which is how it learns that nobody plays: most stop then by
/// themselves. Not the launchers: many games for Windows leave the screen instead.
bool stopsUnderMenu(const QString &app, const QStringList &categories);
/// Whether it goes back a page or a folder with the key Back, which others made for a mouse do not know.
bool knowsBack(const QStringList &categories);

/// Whether every website opens in it, and the parental lock of Crumpet Browser says nothing about it.
bool isAnotherBrowser(const QString &id, const QStringList &categories);

/// A window that wants to be in front by itself. A big app does so once more when it has loaded.
struct Asks {
    bool atHome = false;  ///< nothing else is in front
    bool wanted = false;  ///< somebody chose this window, or closed the one before it
    qint64 leftAgo = -1;  ///< how long ago somebody left it, or its app, soon after it came
    QString app;          ///< empty when it is not known
    QString starts;       ///< the app that somebody waits for now
};
/// Whether it stays behind the home screen.
bool staysBehind(const Asks &asks);
/// Whether the arrows move a pointer in it before anybody chose. `plugged`: the kinds of things::Thing here.
/// In an app made for a desk not where a mouse or a keyboard is: its Enter would click instead of ending a line.
bool beginsWithPointer(const QString &app, const QStringList &categories, const QStringList &plugged);
/// Whether a start that was called off can simply be ended: our small apps have nothing to lose yet. The
/// browser and Crumpet Market take long to start, and may be wanted again.
bool endsWhenLeft(const QString &app);

/// OK as a mouse's button. A short press clicks. Held while the arrows move, it draws until it is let
/// go. Held without them it stays down, until the next press.
class Grip
{
public:
    enum Does { Nothing, Press, Release, Stays };
    static constexpr int staysAfter = 600;
    Does down(qint64 now);
    Does up(qint64 now);
    void moved() { m_moved = true; }
    /// Something else gets the keys.
    Does letGo();
    bool stays() const { return m_stays; }

private:
    qint64 m_since = -1;
    bool m_moved = false, m_stays = false;
};

/// How fast an arrow that is held for so long moves the pointer, in heights of the screen in a second:
/// slowly at first, or nobody would meet a small button.
double pointerSpeed(qint64 held);
/// How far one press of an arrow moves it, to the sides or up and down. Two presses are about one card
/// of a game further. Up and down it is half of that, and the fifth press doubles it: most lists have lines, and the first press led over
/// the one below. Whoever turns back has passed what they were after: each turn halves the step, so
/// also a small button is met in a few presses. It does not matter how long somebody looks in between.
class Aim
{
public:
    static constexpr double full = 0.12, least = 0.0075; ///< in heights of the screen
    explicit Aim(double first = full, int many = 3) : m_step(first), m_first(first), m_many(many) {}
    /// 1 or -1. That many presses the same way double the step again.
    double press(int way);
    /// What comes next may be far away, or right beside it when the click missed. In a list it is a line again.
    void clicked();

private:
    double m_step, m_first;
    int m_many, m_way = 0, m_run = 0;
};

/// The arrows, OK and a controller's Back while they are a mouse. Whatever it pressed it also lets go,
/// or it would go on in an app that nobody holds a key for.
class Hand
{
public:
    enum Key { Up, Down, Left, Right, Ok, Back };
    struct Mouse {
        virtual ~Mouse() = default;
        virtual void move(QPointF by) = 0; ///< in heights of the screen
        virtual void button(bool down) = 0;
        virtual void back(bool down) = 0;
    };
    /// How fast a press gets there, in heights of the screen in a second, so that the eye can follow.
    static constexpr double glide = 1.2;
    /// An arrow that is held for longer than this goes on by itself.
    static constexpr qint64 goesOn = 350;
    explicit Hand(Mouse &mouse) : m_mouse(mouse) {}
    void key(Key key, bool down, qint64 now);
    /// As long as `moves`, many times in a second.
    void step(qint64 now);
    bool moves() const { return !m_arrows.isEmpty() || !m_left.isNull(); }
    bool stays() const { return m_grip.stays(); }
    /// Something else gets the keys, another window comes, or a controller is gone.
    void letGo();

private:
    void press(Grip::Does does);
    void run(QPointF by);
    QPointF way() const;
    Mouse &m_mouse;
    Grip m_grip;
    QSet<Key> m_arrows;
    qint64 m_since = 0, m_last = 0;
    QPointF m_left; // of the presses, still to go
    Aim m_across, m_along{Aim::full / 2, 5};
    bool m_back = false;
};

/// How a Wi-Fi network lets people in, from what it says about itself.
enum class Join { Open, Encrypted, Password, NewPassword, Cannot };
struct Wifi {
    bool locked = false;  ///< it says that it is not open, in whatever way
    bool psk = false;     ///< WPA2 with a password
    bool sae = false;     ///< WPA3 with a password
    bool owe = false;     ///< open, but nobody else can listen in
    bool oweToo = false;  ///< open, with such a network beside it
};
/// `Cannot` is for what needs more than a password, as at many workplaces, and for WEP, which
/// protects nothing.
Join joinBy(const Wifi &wifi);

/// What a Bluetooth device is, as far as a TV cares.
enum class Kind { Remote, Controller, Keyboard, Mouse, Sound, Other };
/// From BlueZ's name for a picture of it, the number for its looks that newer devices send, and
/// what it says it can do.
Kind bluetoothKind(const QString &icon, quint16 appearance, const QStringList &services);
/// The drawing in ui/signs for it.
QString signOf(Kind kind);

/// What is printed on the buttons of a controller, by its maker and model as USB knows them.
struct Buttons {
    QString ok, back, more; ///< empty when it is not known: then a remote's words are used
    bool okIsEast = false;  ///< OK is on the right and Back at the bottom, as Nintendo's owners expect
    bool saysHome = false;  ///< the button for Home has that word or drawing on it
};
Buttons buttonsOf(quint16 maker, quint16 model);
/// Cheap and old controllers call themselves a joystick, and Linux numbers their buttons as one's. Gives the
/// number that the button in that place has on a game controller, or 0.
int buttonOfJoystick(int code);
/// Whether an axis of a joystick is a stick or a cross. X and Y of a steering wheel can be pedals, which rest at
/// their end and would be held for ever.
class JoystickAxis
{
public:
    /// \p far is where it is now, from -1 to 1. Gives whether that counts.
    bool counts(double far);

private:
    enum { Unknown, AtEnd, Stick, Pedal } m_is = Unknown;
};

/// How full a battery is, from the kernel's files on it: 0 to 100, or -1 when it does not say.
/// Some controllers only know a word, which is made a number here.
int batteryOf(const QString &capacity, const QString &level);
/// What has that battery, from the kernel's name for the battery and for the model, which controllers often lack.
Kind batteryKind(const QString &id, const QString &model);

/// How a language writes a date in full, without the year: "dddd, MMMM d, yyyy" becomes
/// "dddd, MMMM d". The words between the parts are the language's own.
QString withoutYear(QString format);

/// What the volume becomes, in percent, kept between nothing and all.
int volumeStep(int percent, int by);

/// Whether what the sound server says about the volume counts again after somebody has chosen one. A slow
/// device can take seconds to say the new one. Going by the old one until then would undo the next press.
bool volumeSettled(int wanted, int said, int seconds);

/// How far an app says that it is with its work, in percent, or -1 when it has none. "says" has the names
/// that Ubuntu's Unity gave to these, which browsers, file managers and Plasma's panel use too.
int percentDone(const QVariantMap &says);

/// What the home screen's music is multiplied with, from its own volume in percent. At 50 it is as
/// loud as it was made. From there it can be turned down a lot, and up only a little (10 dB), so
/// that it stays behind everything else.
float musicLevel(int percent);

/// What sound comes out of, from the names PipeWire gives the output, its plug and its form:
/// "tv", "headphones", "digital" or "speakers". Empty for what has a name of its own, such as
/// headphones over Bluetooth or USB.
QString soundFrom(const QString &output, const QString &plug, const QString &form);
/// The ways out of a sound card that one of its profiles switches on, by PipeWire's name of the
/// profile: "analog", "iec958" (digital), "hdmi", and "hdmi-extra1" for its second HDMI. In stereo or with more
/// speakers it is the same way. Empty for cards that switch on everything at once.
QStringList soundWays(const QString &profile);
/// Whether an output is that way out of that card.
bool soundIs(const QString &output, const QString &card, const QString &way);

/// How the last video did with "Sharper video", from what KWin's effect says about itself: the name
/// of its filter, "slow" when the graphics chip was too slow for all of them, "broken" when it can't
/// draw them, or "waiting" when there was no video yet.
QString howVideoDid(const QVariantMap &state);

}
