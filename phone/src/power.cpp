#include "power.h"
#include <KGlobalAccel>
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

    auto bus = QDBusConnection::sessionBus();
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
    m_locked = locked;
    Q_EMIT changed();
}

void Power::lock(bool dark)
{
    if (m_locked) {
        if (dark)
            screenOff();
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
            screenOff();
        watcher->deleteLater();
    });
}

void Power::screenOff()
{
    auto *dpms = new KScreen::Dpms(this);
    dpms->switchMode(KScreen::Dpms::Off);
    dpms->deleteLater();
}

void Power::usePlasma()
{
    if (!QProcess::startDetached(u"crumpet-phone-switch"_s, {u"plasma"_s}))
        Q_EMIT couldNot(tr("The switch to Plasma Mobile is not installed."));
}
