#include "power.h"
#include <KGlobalAccel>
#include <KIdleTime>
#include <KScreenDpms/Dpms>
#include <QAction>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGuiApplication>
#include <QProcess>

using namespace Qt::StringLiterals;

/// A locked phone that nobody touches for this long goes dark.
static constexpr int patience = 30000;
/// And this long after a call woke it: that may ring for a minute with nobody touching it.
static constexpr int ringing = 90000;

static const auto saver = u"org.freedesktop.ScreenSaver"_s, saverPath = u"/ScreenSaver"_s;

Power::Power(QObject *parent)
    : QObject(parent)
{
    // KWin itself tells a press from holding the button for a second, and has a key for each.
    // While the screen is off it keeps the press that turns it on, so a press always turns it off.
    const auto on = [this](Qt::Key key, const QString &id, const QString &name, auto what) {
        auto *action = new QAction(name, this);
        action->setObjectName(id);
        KGlobalAccel::stealShortcutSystemwide(key);
        KGlobalAccel::self()->setShortcut(action, {QKeySequence(key)}, KGlobalAccel::NoAutoloading);
        connect(action, &QAction::triggered, this, what);
    };
    on(Qt::Key_PowerOff, u"power"_s, tr("Power button"), [this] { lock(true); });
    on(Qt::Key_PowerDown, u"power-held"_s, tr("Power button, held"), [this] {
        if (!m_locked)
            Q_EMIT menu();
    });

    // Or logind turns the phone off at the first press.
    auto ask = QDBusMessage::createMethodCall(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s, u"Inhibit"_s);
    ask << u"handle-power-key"_s << u"Crumpet"_s << u"The button locks the phone"_s << u"block"_s;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(ask), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<QDBusUnixFileDescriptor> reply = *watcher;
        if (!reply.isError())
            m_mine = reply.value(); // Held for as long as this program runs.
        watcher->deleteLater();
    });

    // Plasma's power service would do this. KWin does not count the time while a film plays.
    auto *idle = KIdleTime::instance();
    m_dark.setSingleShot(true);
    connect(&m_dark, &QTimer::timeout, this, &Power::rest);
    connect(idle, &KIdleTime::timeoutReached, this, [this, idle] {
        m_unused = true;
        idle->catchNextResumeEvent();
        rest();
    });
    connect(idle, &KIdleTime::resumingFromIdle, this, [this] {
        m_unused = false;
        m_dark.stop();
    });
    idle->addIdleTimeout(patience);

    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(u"/org/kde/Solid/PowerManagement"_s, this, QDBusConnection::ExportScriptableSlots);
    if (!bus.registerService(u"org.kde.Solid.PowerManagement"_s))
        qWarning("Something else wakes the screen already");
    bus.connect(saver, saverPath, saver, u"ActiveChanged"_s, this, SLOT(setLocked(bool)));
    // It starts locked, before this program does.
    auto *is = new QDBusPendingCallWatcher(bus.asyncCall(QDBusMessage::createMethodCall(saver, saverPath, saver, u"GetActive"_s)), this);
    connect(is, &QDBusPendingCallWatcher::finished, this, [this, is] {
        const QDBusPendingReply<bool> reply = *is;
        if (!reply.isError())
            setLocked(reply.value());
        is->deleteLater();
    });
}

void Power::setLocked(bool locked)
{
    // It may lock by itself long after the last touch, and open without one.
    if (locked && !m_locked)
        m_dark.start(patience);
    else if (!locked && m_locked)
        screen(true);
    m_locked = locked;
    Q_EMIT changed();
}

void Power::lock(bool dark)
{
    if (m_locked) {
        if (dark)
            screen(false);
        return;
    }
    // Asked twice in its first moments, the locker stops and starts again.
    if (m_locking)
        return;
    m_locking = true;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(saver, saverPath, saver, u"Lock"_s)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, dark] {
        m_locking = false;
        if (watcher->isError())
            Q_EMIT couldNot(watcher->error().message());
        // Dark only once it is covered, or the app is seen for a moment when it wakes.
        if (dark)
            screen(false);
        watcher->deleteLater();
    });
}

void Power::wakeup()
{
    screen(true);
    m_rings.setRemainingTime(ringing);
    m_dark.start(ringing);
}

/// Goes dark, if nobody needs to see it.
void Power::rest()
{
    if (!m_locked || !m_unused)
        return;
    if (m_rings.hasExpired())
        screen(false);
    else
        m_dark.start(int(m_rings.remainingTime()));
}

void Power::screen(bool on)
{
    auto *dpms = new KScreen::Dpms(this);
    dpms->switchMode(on ? KScreen::Dpms::On : KScreen::Dpms::Off);
    dpms->deleteLater();
}

void Power::usePlasma()
{
    if (!QProcess::startDetached(u"crumpet-phone-switch"_s, {u"plasma"_s}))
        Q_EMIT couldNot(tr("The switch to Plasma Mobile is not installed."));
}
