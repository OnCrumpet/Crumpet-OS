#include "turning.h"
#include "qwayland-kde-output-device-v2.h"
#include "qwayland-kde-output-management-v2.h"
#include <QGuiApplication>
#include <QPointer>
#include <QSettings>
#include <QWaylandClientExtension>
#include <functional>
#include <vector>

using namespace Qt::StringLiterals;

// A screen as KWin describes it. What is new counts from "done" on.
class TurningScreen : public QtWayland::kde_output_device_v2
{
public:
    struct State {
        bool enabled = false, able = false;
        uint policy = auto_rotate_policy_in_tablet_mode;
        int turned = 0;
        bool operator==(const State &) const = default;
    };
    TurningScreen(struct ::kde_output_device_v2 *screen, std::function<void()> changed, std::function<void(TurningScreen *)> gone)
        : QtWayland::kde_output_device_v2(screen)
        , m_changed(std::move(changed))
        , m_gone(std::move(gone))
    {
    }
    ~TurningScreen() override
    {
        if (qGuiApp)
            release();
    }
    State now;

protected:
    void kde_output_device_v2_geometry(int32_t, int32_t, int32_t, int32_t, int32_t, const QString &, const QString &, int32_t turned) override { m_next.turned = turned; }
    void kde_output_device_v2_enabled(int32_t enabled) override { m_next.enabled = enabled; }
    void kde_output_device_v2_capabilities(uint32_t can) override { m_next.able = can & capability_auto_rotate; }
    void kde_output_device_v2_auto_rotate_policy(uint32_t policy) override { m_next.policy = policy; }
    void kde_output_device_v2_done() override
    {
        if (now == m_next)
            return;
        now = m_next;
        m_changed();
    }
    void kde_output_device_v2_removed() override { m_gone(this); } // Deletes this.

private:
    State m_next;
    std::function<void()> m_changed;
    std::function<void(TurningScreen *)> m_gone;
};

class TurningScreens : public QWaylandClientExtensionTemplate<TurningScreens>, public QtWayland::kde_output_device_registry_v2
{
public:
    explicit TurningScreens(Turning *turning)
        : QWaylandClientExtensionTemplate(kde_output_device_registry_v2_interface.version)
        , m_turning(turning)
    {
        initialize();
    }
    ~TurningScreens() override
    {
        all.clear();
        if (qGuiApp && isActive())
            kde_output_device_registry_v2_destroy(object());
    }
    /// The one that can turn. KWin only says so of a built-in screen, and only while there is a sensor.
    TurningScreen *turns() const
    {
        for (const auto &one : all)
            if (one->now.enabled && one->now.able)
                return one.get();
        return nullptr;
    }
    std::vector<std::unique_ptr<TurningScreen>> all;

protected:
    void kde_output_device_registry_v2_output(struct ::kde_output_device_v2 *screen) override
    {
        const auto changed = [this] { Q_EMIT m_turning->changed(); };
        all.push_back(std::make_unique<TurningScreen>(screen, changed, [this](TurningScreen *gone) {
            Turning *const turning = m_turning; // This function goes with the screen.
            std::erase_if(all, [gone](const auto &one) { return one.get() == gone; });
            Q_EMIT turning->changed();
        }));
    }

private:
    Turning *m_turning;
};

class TurningRequests : public QWaylandClientExtensionTemplate<TurningRequests>, public QtWayland::kde_output_management_v2
{
public:
    TurningRequests()
        : QWaylandClientExtensionTemplate(kde_output_management_v2_interface.version)
    {
        initialize();
    }
    ~TurningRequests() override
    {
        if (qGuiApp && isActive())
            kde_output_management_v2_destroy(object());
    }
};

// One change. It lives until KWin has answered.
class TurningRequest : public QtWayland::kde_output_configuration_v2
{
public:
    TurningRequest(struct ::kde_output_configuration_v2 *request, Turning *turning)
        : QtWayland::kde_output_configuration_v2(request)
        , m_turning(turning)
    {
    }

protected:
    void kde_output_configuration_v2_failure_reason(const QString &why) override { m_why = why; }
    void kde_output_configuration_v2_applied() override { end(); }
    void kde_output_configuration_v2_failed() override
    {
        if (m_turning)
            Q_EMIT m_turning->couldNot(m_why);
        end();
    }

private:
    void end()
    {
        destroy();
        delete this;
    }
    QPointer<Turning> m_turning;
    QString m_why;
};

struct Turning::Parts {
    explicit Parts(Turning *turning, When when)
        : screens(turning)
        , when(when)
    {
    }
    TurningRequests requests;
    TurningScreens screens;
    const When when;
    bool asked = false;
};

static QSettings kept()
{
    return QSettings(u"crumpet-turning"_s, u"settings"_s);
}

Turning::Turning(When when, QObject *parent)
    : QObject(parent)
    , m(std::make_unique<Parts>(this, when))
{
    // KWin begins with "in tablet mode", and takes a phone with a mouse for a computer. Said once: a request that is
    // refused must not be asked for ever.
    connect(this, &Turning::changed, this, [this] {
        const auto *screen = m->screens.turns();
        // For when it is unlocked. Whoever locks it in System Settings comes back to this as well.
        if (screen && m->when != When::Always && screen->now.policy != TurningScreen::auto_rotate_policy_never)
            kept().setValue(u"before"_s, screen->now.policy);
        if (m->when != When::Always || m->asked || !screen || screen->now.policy != TurningScreen::auto_rotate_policy_in_tablet_mode)
            return;
        m->asked = true;
        ask(false);
    });
}

Turning::~Turning() = default;

bool Turning::able() const
{
    return m->screens.turns();
}

bool Turning::locked() const
{
    const auto *screen = m->screens.turns();
    return screen && screen->now.policy == TurningScreen::auto_rotate_policy_never;
}

int Turning::turned() const
{
    if (const auto *screen = m->screens.turns())
        return screen->now.turned;
    // Turned in the settings, where no sensor does it. With several screens nobody knows which one is meant.
    int turned = 0, screens = 0;
    for (const auto &one : m->screens.all)
        if (one->now.enabled) {
            turned = one->now.turned;
            ++screens;
        }
    return screens == 1 ? turned : 0;
}

void Turning::setLocked(bool lock)
{
    if (lock != locked())
        ask(lock);
}

void Turning::ask(bool lock)
{
    auto *screen = m->screens.turns();
    if (!screen || !m->requests.isActive())
        return;
    auto *request = new TurningRequest(m->requests.create_configuration(), this);
    // Only whether it turns, and nothing about the direction. KWin keeps how somebody wanted the screen to stand apart
    // from how it stands now, and goes back to that when the sensor does not count: in a laptop that is unfolded again. With the
    // direction said along with the lock, that laptop would stand on its side for good, and nobody can ask KWin what it was before.
    // A computer goes back to what was chosen before, maybe in System Settings.
    const uint before = kept().value(u"before"_s).toUInt();
    const bool known = m->when != When::Always && (before == TurningScreen::auto_rotate_policy_in_tablet_mode || before == TurningScreen::auto_rotate_policy_always);
    request->set_auto_rotate_policy(screen->object(), lock ? uint(TurningScreen::auto_rotate_policy_never) : known ? before : uint(m->when));
    request->apply();
}
