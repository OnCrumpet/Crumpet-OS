#include "pointer.h"
#include "keys.h"
#include "../setup/src/things.h"
#include <KService>
#include "qwayland-fake-input.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QFile>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QScreen>
#include <QWaylandClientExtension>
#include <linux/input-event-codes.h>
#include <utility>

using namespace Qt::StringLiterals;

class Pointer::Kwin : public QWaylandClientExtensionTemplate<Pointer::Kwin>, public QtWayland::org_kde_kwin_fake_input, public decide::Hand::Mouse
{
public:
    Kwin()
        : QWaylandClientExtensionTemplate(4)
    {
        connect(this, &QWaylandClientExtension::activeChanged, this, [this] { introduce(); });
        initialize();
        introduce();
    }
    ~Kwin() override
    {
        if (isActive())
            destroy();
    }
    void move(QPointF by) override
    {
        const int height = QGuiApplication::primaryScreen()->geometry().height();
        if (isActive())
            pointer_motion(wl_fixed_from_double(by.x() * height), wl_fixed_from_double(by.y() * height));
    }
    void button(bool down) override
    {
        if (isActive())
            org_kde_kwin_fake_input::button(BTN_LEFT, down);
    }
    void back(bool down) override
    {
        if (isActive())
            keyboard_key(KEY_ESC, down);
    }

private:
    void introduce()
    {
        if (!isActive())
            return;
        authenticate(u"Crumpet Home"_s, u"The arrows of a remote move the pointer"_s);
        qInfo("KWin lets the arrows move a pointer"); // tools/checks/tv/the-pointer.sh looks for this.
    }
};

Pointer::Pointer(Keys *keys, QObject *parent)
    : QObject(parent)
    , m_kwin(std::make_unique<Kwin>())
    , m_keys(keys)
    , m_held(*m_kwin)
    , m_choices(u"crumpet-home"_s, u"pointer"_s)
{
    m_clock.start();
    m_moves.setInterval(16);
    m_moves.setTimerType(Qt::PreciseTimer);
    connect(&m_moves, &QTimer::timeout, this, [this] {
        m_held.step(m_clock.elapsed());
        if (!m_held.moves())
            m_moves.stop();
    });
    // A little later than whatever was over the app gives the keys back, or its last press would click.
    m_takes.setInterval(400);
    m_takes.setSingleShot(true);
    connect(&m_takes, &QTimer::timeout, this, [this] { m_keys->steer(&m_hand); });
    connect(m_keys, &Keys::taken, this, [this](QWindow *whose) {
        if (whose == &m_hand)
            return;
        // Something else has them now, so nothing here may still be held.
        letGo();
        if (m_on && !whose)
            m_takes.start();
        else
            m_takes.stop();
    });
    connect(m_kwin.get(), &QWaylandClientExtension::activeChanged, this, [this] {
        decideAgain();
        Q_EMIT changed();
    });
    m_hand.installEventFilter(this);
    stayInSight(false); // A home screen that stopped may have left it so.
}

Pointer::~Pointer()
{
    m_held.letGo();
}

void Pointer::letGo()
{
    m_moves.stop();
    m_held.letGo();
    Q_EMIT changed();
}

bool Pointer::able() const
{
    return m_kwin->isActive();
}

static QStringList categoriesOf(const QString &app)
{
    const auto entry = KService::serviceByStorageId(app + u".desktop"_s);
    return entry ? entry->categories() : QStringList();
}

static QStringList plugged()
{
    QStringList kinds;
    QFile list(u"/proc/bus/input/devices"_s);
    if (!list.open(QIODevice::ReadOnly))
        return kinds;
    const auto all = things::in(QString::fromUtf8(list.readAll()));
    for (const things::Thing &one : all)
        kinds << one.kind;
    return kinds;
}

bool Pointer::fits(const QString &app) const
{
    return m_choices.contains(app) ? m_choices.value(app).toBool() : decide::beginsWithPointer(app, categoriesOf(app), plugged());
}

bool Pointer::stopsUnderMenu(const QString &app) const
{
    return decide::stopsUnderMenu(app, categoriesOf(app));
}

bool Pointer::backUnknown() const
{
    return m_on && !decide::knowsBack(categoriesOf(m_app));
}

void Pointer::escape()
{
    m_kwin->back(true);
    m_kwin->back(false);
}

bool Pointer::tellsOfIt(const QString &app)
{
    // Not among the choices, which have the names of the apps.
    const QString key = u"told/"_s + app;
    if (!able() || m_on || m_choices.contains(app) || m_choices.contains(key) || !decide::madeForDesk(app, categoriesOf(app)))
        return false;
    m_choices.setValue(key, true);
    return true;
}

void Pointer::choose(const QString &app, bool on)
{
    m_choices.setValue(app, on);
    decideAgain();
    Q_EMIT changed();
}

void Pointer::toMiddle()
{
    if (!able())
        return;
    const QRectF screen = QGuiApplication::primaryScreen()->geometry();
    m_kwin->pointer_motion_absolute(wl_fixed_from_double(screen.center().x()), wl_fixed_from_double(screen.center().y()));
}

void Pointer::put(qreal x, qreal y)
{
    if (able())
        m_kwin->pointer_motion_absolute(wl_fixed_from_double(x), wl_fixed_from_double(y));
}

void Pointer::outOfTheWay()
{
    if (!able())
        return;
    m_aside = true;
    // Not all the way: some games scroll then.
    const QRectF screen = QGuiApplication::primaryScreen()->geometry();
    m_kwin->pointer_motion_absolute(wl_fixed_from_double(screen.right() - 12), wl_fixed_from_double(screen.center().y()));
}

void Pointer::setApp(const QString &app)
{
    if (m_app == app)
        return;
    m_app = app;
    decideAgain();
    Q_EMIT changed();
}

void Pointer::setWindow(const QString &window)
{
    if (m_window == window)
        return;
    m_window = window;
    letGo();
}

/// KWin hides a pointer that rests. With a remote it rests most of the time, and nobody finds it again.
void Pointer::stayInSight(bool on)
{
    auto call = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Effects"_s, u"org.kde.kwin.Effects"_s, on ? u"unloadEffect"_s : u"loadEffect"_s);
    call << u"hidecursor"_s;
    QDBusConnection::sessionBus().asyncCall(call);
}

void Pointer::decideAgain()
{
    const bool on = able() && !m_app.isEmpty() && fits(m_app);
    if (m_on == on)
        return;
    m_on = on;
    stayInSight(on);
    if (on) {
        // Nobody would find it at the edge.
        if (std::exchange(m_aside, false))
            toMiddle();
        m_takes.start();
    } else {
        m_takes.stop();
        // Not when something over the app has them by now.
        if (m_keys->whose() == &m_hand)
            m_keys->take(nullptr);
    }
    Q_EMIT changed();
}

bool Pointer::eventFilter(QObject *hand, QEvent *event)
{
    if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease)
        return QObject::eventFilter(hand, event);
    // One that was sent before something else got the keys may still arrive here.
    const auto *press = static_cast<QKeyEvent *>(event);
    if (!m_on || m_keys->whose() != &m_hand || press->isAutoRepeat())
        return true;
    using decide::Hand;
    static const QHash<int, Hand::Key> keys{{Qt::Key_Up, Hand::Up}, {Qt::Key_Down, Hand::Down}, {Qt::Key_Left, Hand::Left}, {Qt::Key_Right, Hand::Right},
                                            {Qt::Key_Return, Hand::Ok}, {Qt::Key_Enter, Hand::Ok}, {Qt::Key_Select, Hand::Ok},
                                            // Of a controller. A remote's goes to the app by itself.
                                            {Qt::Key_Escape, Hand::Back}};
    const auto key = keys.constFind(press->key());
    if (key == keys.cend())
        return true;
    // Of a remote it comes from Keys.
    if (*key == Hand::Back && backUnknown()) {
        if (event->type() == QEvent::KeyPress)
            Q_EMIT back();
        return true;
    }
    const bool stayed = holds();
    m_held.key(*key, event->type() == QEvent::KeyPress, m_clock.elapsed());
    if (!m_held.moves())
        m_moves.stop();
    else if (!m_moves.isActive())
        m_moves.start();
    if (stayed != holds())
        Q_EMIT changed();
    return true;
}
