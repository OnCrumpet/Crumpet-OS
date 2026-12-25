#include "pointer.h"
#include "keys.h"
#include "qwayland-fake-input.h"
#include <QGuiApplication>
#include <QKeyEvent>
#include <QScreen>
#include <QWaylandClientExtension>
#include <linux/input-event-codes.h>

using namespace Qt::StringLiterals;

class Pointer::Kwin : public QWaylandClientExtensionTemplate<Pointer::Kwin>, public QtWayland::org_kde_kwin_fake_input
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

private:
    void introduce()
    {
        if (isActive())
            authenticate(u"Crumpet Home"_s, u"The arrows of a remote move the pointer"_s);
    }
};

Pointer::Pointer(Keys *keys, QObject *parent)
    : QObject(parent)
    , m_kwin(std::make_unique<Kwin>())
    , m_keys(keys)
    , m_choices(u"crumpet-home"_s, u"pointer"_s)
{
    m_clock.start();
    m_moves.setInterval(16);
    m_moves.setTimerType(Qt::PreciseTimer);
    connect(&m_moves, &QTimer::timeout, this, &Pointer::step);
    // A little later than whatever was over the app gives the keys back, or its last press would click.
    m_takes.setInterval(400);
    m_takes.setSingleShot(true);
    connect(&m_takes, &QTimer::timeout, this, [this] { m_keys->steer(&m_hand); });
    connect(m_keys, &Keys::taken, this, [this](QWindow *whose) {
        if (whose == &m_hand)
            return;
        // Something else has them now, so nothing here may still be held.
        m_down.clear();
        m_moves.stop();
        press(m_grip.letGo());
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
}

Pointer::~Pointer()
{
    press(m_grip.letGo());
}

bool Pointer::able() const
{
    return m_kwin->isActive();
}

bool Pointer::fits(const QString &app) const
{
    return m_choices.value(app, decide::onlyKnowsMouse(app)).toBool();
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

void Pointer::setApp(const QString &app)
{
    if (m_app == app)
        return;
    m_app = app;
    decideAgain();
    Q_EMIT changed();
}

void Pointer::decideAgain()
{
    const bool on = able() && !m_app.isEmpty() && fits(m_app);
    if (m_on == on)
        return;
    m_on = on;
    if (on) {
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
    const bool down = event->type() == QEvent::KeyPress;
    // One that was sent before something else got the keys may still arrive here.
    if (!m_on || m_keys->whose() != &m_hand)
        return true;
    const auto *press = static_cast<QKeyEvent *>(event);
    switch (press->key()) {
    case Qt::Key_Up: case Qt::Key_Down: case Qt::Key_Left: case Qt::Key_Right:
        if (press->isAutoRepeat())
            break;
        if (!down) {
            m_down.remove(press->key());
        } else {
            if (m_down.isEmpty())
                m_since = m_last = m_clock.elapsed();
            m_down.insert(press->key());
        }
        if (m_down.isEmpty())
            m_moves.stop();
        else if (!m_moves.isActive())
            m_moves.start();
        break;
    case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Select:
        if (!press->isAutoRepeat())
            this->press(down ? m_grip.down(m_clock.elapsed()) : m_grip.up(m_clock.elapsed()));
        break;
    case Qt::Key_Escape:
        // Of a controller. A remote's goes to the app by itself.
        if (!press->isAutoRepeat())
            m_kwin->keyboard_key(KEY_ESC, down);
        break;
    }
    return true;
}

void Pointer::press(decide::Grip::Does does)
{
    if (does == decide::Grip::Nothing)
        return;
    if (does != decide::Grip::Stays && able())
        m_kwin->button(BTN_LEFT, does == decide::Grip::Press);
    Q_EMIT changed();
}

void Pointer::step()
{
    const qint64 now = m_clock.elapsed();
    const auto way = [this](Qt::Key less, Qt::Key more) { return int(m_down.contains(more)) - int(m_down.contains(less)); };
    const QPointF by = QPointF(way(Qt::Key_Left, Qt::Key_Right), way(Qt::Key_Up, Qt::Key_Down))
        * decide::pointerSpeed(now - m_since) * QGuiApplication::primaryScreen()->geometry().height() * (now - m_last) / 1000;
    m_last = now;
    if (by.isNull() || !able())
        return;
    m_grip.moved();
    m_kwin->pointer_motion(wl_fixed_from_double(by.x()), wl_fixed_from_double(by.y()));
}
