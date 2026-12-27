#include "pads.h"
#include "decide.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileSystemWatcher>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QSettings>
#include <QSocketNotifier>
#include <QWindow>
#include <cstdlib>
#include <ctime>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <utility>

using namespace Qt::StringLiterals;

/// From -1 to 1.
static double farOf(const input_absinfo &range, int value)
{
    const double half = (range.maximum - range.minimum) / 2.0;
    return half > 0 ? (value - range.minimum - half) / half : 0;
}

struct Pads::Pad {
    int file = -1;
    bool ours = false; // no other program hears it
    QSocketNotifier *news = nullptr;
    decide::Buttons buttons;
    QString which;
    input_absinfo x{}, y{};
    bool joystick = false;
    decide::JoystickAxis isX, isY;
    bool home = false; // its Home button is down
    int across = 0, down = 0;       // the stick
    int hatAcross = 0, hatDown = 0; // the cross
    ~Pad()
    {
        delete news;
        ::close(file);
    }
};

Pads::Pads(bool takes, QObject *parent)
    : QObject(parent), m_takes(takes)
{
    // One that is plugged in shows up as a file, and becomes readable a moment later.
    auto *watch = new QFileSystemWatcher({u"/dev/input"_s}, this);
    auto *settle = new QTimer(this);
    settle->setSingleShot(true);
    settle->setInterval(700);
    connect(watch, &QFileSystemWatcher::directoryChanged, settle, qOverload<>(&QTimer::start));
    connect(settle, &QTimer::timeout, this, &Pads::look);
    connect(&m_repeat, &QTimer::timeout, this, [this] {
        // When this program was busy, the release may be waiting to be read, and one short press would
        // move two lines. So what is waiting is read first.
        if (!std::exchange(m_sure, true)) {
            m_repeat.start(30);
            return;
        }
        m_repeat.setInterval(110);
        send(m_held, true);
    });
    connect(qGuiApp, &QGuiApplication::focusWindowChanged, this, &Pads::settleAll);
    look();
    m_started = true;
}

static QVariantMap wordsOf(const decide::Buttons &buttons)
{
    if (buttons.ok.isEmpty())
        return {};
    return {{u"ok"_s, buttons.ok}, {u"back"_s, buttons.back}, {u"more"_s, buttons.more}, {u"home"_s, buttons.saysHome}};
}

void Pads::look()
{
    const auto files = QDir(u"/dev/input"_s).entryList({u"event*"_s}, QDir::System);
    for (const QString &name : files) {
        const QString path = u"/dev/input/"_s + name;
        if (m_pads.contains(path))
            continue;
        // Only controllers are open to the person signed in. Keyboards and remotes are not.
        const int file = ::open(path.toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (file < 0)
            continue;
        unsigned char keys[KEY_MAX / 8 + 1] = {};
        ioctl(file, EVIOCGBIT(EV_KEY, sizeof keys), keys);
        const auto has = [&keys](int key) { return keys[key / 8] & (1 << (key % 8)); };
        // Many cheap and old controllers call themselves a joystick, and Linux then numbers their buttons as one's.
        const bool joystick = !has(BTN_GAMEPAD) && has(BTN_THUMB) && has(BTN_THUMB2);
        if (!has(BTN_GAMEPAD) && !joystick) {
            ::close(file);
            continue;
        }
        // How long a button was down must not depend on the network setting the time meanwhile.
        int clock = CLOCK_MONOTONIC;
        ioctl(file, EVIOCSCLOCKID, &clock);
        auto *pad = new Pad;
        pad->file = file;
        pad->joystick = joystick;
        input_id id{};
        if (ioctl(file, EVIOCGID, &id) == 0) {
            pad->buttons = decide::buttonsOf(id.vendor, id.product);
            pad->which = u"%1:%2"_s.arg(id.vendor, 4, 16, u'0').arg(id.product, 4, 16, u'0');
        }
        ioctl(file, EVIOCGABS(ABS_X), &pad->x);
        ioctl(file, EVIOCGABS(ABS_Y), &pad->y);
        // The kernel may know already where they rest. 0 can also mean that it was told nothing yet.
        if (pad->x.value)
            pad->isX.counts(farOf(pad->x, pad->x.value));
        if (pad->y.value)
            pad->isY.counts(farOf(pad->y, pad->y.value));
        pad->news = new QSocketNotifier(file, QSocketNotifier::Read);
        connect(pad->news, &QSocketNotifier::activated, this, [this, path] { read(path); });
        m_pads.insert(path, pad);
        settleWhose(pad);
        takeUpLast(); // One without a cable may only be here now.
        // Steam makes one of its own for each game, which nobody has in their hands.
        if (m_started && pad->which != "28de:11ff"_L1) {
            char name[128] = {};
            ioctl(file, EVIOCGNAME(sizeof name - 1), name);
            Q_EMIT plugged(QString::fromUtf8(name).trimmed(), wordsOf(pad->buttons));
        }
    }
}

void Pads::read(const QString &path)
{
    Pad *pad = m_pads.value(path);
    input_event event;
    ssize_t got;
    const auto toward = [](const input_absinfo &range, int value, int was) {
        const double far = farOf(range, value);
        // It has to come well back before it counts as let go, or it flutters.
        return std::abs(far) > (was ? 0.35 : 0.6) ? (far > 0 ? 1 : -1) : 0;
    };
    while ((got = ::read(pad->file, &event, sizeof event)) == sizeof event) {
        const quint64 at = quint64(event.input_event_sec) * 1000 + event.input_event_usec / 1000;
        if (event.type == EV_KEY && event.value != 2) {
            const bool down = event.value;
            const bool east = pad->buttons.okIsEast;
            if (down)
                takeUp(*pad);
            switch (pad->joystick ? decide::buttonOfJoystick(event.code) : event.code) {
            case BTN_MODE: pad->home = down; Q_EMIT homeButton(down); break;
            case BTN_SOUTH: send(east ? Qt::Key_Escape : Qt::Key_Return, down, at); break;
            case BTN_EAST: send(east ? Qt::Key_Return : Qt::Key_Escape, down, at); break;
            case BTN_NORTH: case BTN_START: send(Qt::Key_Menu, down, at); break;
            case BTN_DPAD_UP: send(Qt::Key_Up, down, at); break;
            case BTN_DPAD_DOWN: send(Qt::Key_Down, down, at); break;
            case BTN_DPAD_LEFT: send(Qt::Key_Left, down, at); break;
            case BTN_DPAD_RIGHT: send(Qt::Key_Right, down, at); break;
            }
        } else if (event.type == EV_ABS) {
            const auto counts = [&](decide::JoystickAxis &is, const input_absinfo &range) { return !pad->joystick || is.counts(farOf(range, event.value)); };
            const int wasAcross = pad->across | pad->hatAcross, wasDown = pad->down | pad->hatDown;
            switch (event.code) {
            case ABS_X: if (counts(pad->isX, pad->x)) lean(pad->across, toward(pad->x, event.value, pad->across), Qt::Key_Left, Qt::Key_Right, at); break;
            case ABS_Y: if (counts(pad->isY, pad->y)) lean(pad->down, toward(pad->y, event.value, pad->down), Qt::Key_Up, Qt::Key_Down, at); break;
            case ABS_HAT0X: lean(pad->hatAcross, event.value, Qt::Key_Left, Qt::Key_Right, at); break;
            case ABS_HAT0Y: lean(pad->hatDown, event.value, Qt::Key_Up, Qt::Key_Down, at); break;
            }
            // Not when it only trembles on the table.
            if ((pad->across | pad->hatAcross) != wasAcross || (pad->down | pad->hatDown) != wasDown)
                takeUp(*pad);
        }
    }
    settleWhose(pad);
    if (got == 0 || (got < 0 && errno != EAGAIN)) { // Unplugged, maybe with something held.
        m_repeat.stop();
        if (pad->home) // Many are switched off by holding it.
            Q_EMIT homeButtonGone();
        Q_EMIT unplugged();
        delete m_pads.take(path);
        if (m_pads.isEmpty())
            sayRemote(); // It may only be asleep, so it stays the last one.
    }
}

static QSettings kept()
{
    return QSettings(u"crumpet-home"_s, u"settings"_s);
}

void Pads::remember()
{
    m_remembers = true;
    m_last = kept().value("controller").toString();
    takeUpLast();
}

void Pads::takeUpLast()
{
    if (m_last.isEmpty() || !m_buttons.isEmpty())
        return;
    for (const Pad *pad : std::as_const(m_pads))
        if (pad->which == m_last) {
            takeUp(*pad);
            return;
        }
}

void Pads::nowLast(const QString &which)
{
    if (which == m_last)
        return;
    m_last = which;
    if (m_remembers)
        kept().setValue("controller", which);
}

void Pads::takeUp(const Pad &pad)
{
    nowLast(pad.which);
    const QVariantMap now = wordsOf(pad.buttons);
    if (now == m_buttons)
        return;
    m_buttons = now;
    Q_EMIT buttonsChanged();
}

void Pads::putDown()
{
    nowLast({});
    sayRemote();
}

void Pads::sayRemote()
{
    if (m_buttons.isEmpty())
        return;
    m_buttons.clear();
    Q_EMIT buttonsChanged();
}

void Pads::setMenu(QWindow *menu)
{
    m_menu = menu;
    m_repeat.stop();
    settleAll();
}

void Pads::settleAll()
{
    for (Pad *pad : std::as_const(m_pads))
        settleWhose(pad);
}

/// Only between presses: a program that saw a button go down has to see it come up as well.
void Pads::settleWhose(Pad *pad)
{
    const bool ours = m_menu || QGuiApplication::focusWindow();
    if (!m_takes || pad->ours == ours)
        return;
    unsigned char down[KEY_MAX / 8 + 1] = {};
    ioctl(pad->file, EVIOCGKEY(sizeof down), down);
    if (std::any_of(std::begin(down), std::end(down), [](unsigned char some) { return some; }) || pad->across || pad->down || pad->hatAcross || pad->hatDown)
        return;
    pad->ours = ours;
    ioctl(pad->file, EVIOCGRAB, pad->ours ? 1 : 0);
}

void Pads::lean(int &was, int now, Qt::Key less, Qt::Key more, quint64 at)
{
    if (was == now)
        return;
    if (was)
        send(was < 0 ? less : more, false, at);
    if (now)
        send(now < 0 ? less : more, true, at);
    was = now;
}

void Pads::send(Qt::Key key, bool down, quint64 at)
{
    // Held, a direction repeats as a held key does.
    const bool direction = key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_Left || key == Qt::Key_Right;
    const bool again = down && direction && m_repeat.isActive() && m_held == key;
    if (direction && !again) {
        if (down) {
            m_held = key;
            m_sure = false;
            m_repeat.start(570); // With the wait for what is not read yet, as long as KDE's own.
        } else if (m_held == key) {
            m_repeat.stop();
        }
    }
    if (QWindow *window = m_menu ? m_menu.data() : QGuiApplication::focusWindow()) {
        auto *event = new QKeyEvent(down ? QEvent::KeyPress : QEvent::KeyRelease, key, Qt::NoModifier, QString(), again);
        event->setTimestamp(at);
        QCoreApplication::postEvent(window, event);
    } else
        m_repeat.stop();
}
