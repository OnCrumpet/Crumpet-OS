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
    m_clock.start();
    m_still.setInterval(30);
    connect(&m_still, &QTimer::timeout, this, [this] { say(m_button.still(m_clock.elapsed())); });

    auto *action = new QAction(tr("Power button"), this);
    action->setObjectName(u"power"_s);
    for (const auto key : {Qt::Key_PowerOff, Qt::Key_PowerDown})
        KGlobalAccel::stealShortcutSystemwide(key);
    KGlobalAccel::self()->setShortcut(action, {QKeySequence(Qt::Key_PowerOff), QKeySequence(Qt::Key_PowerDown)}, KGlobalAccel::NoAutoloading);
    connect(KGlobalAccel::self(), &KGlobalAccel::globalShortcutActiveChanged, this, [this, action](QAction *which, bool down) {
        if (which != action)
            return;
        if (down) {
            m_button.down(m_clock.elapsed());
            m_still.start();
        } else {
            m_still.stop();
            say(m_button.up(m_clock.elapsed()));
        }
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

void Power::say(decide::HomeButton::Said said)
{
    if (said == decide::HomeButton::Held && !m_locked)
        Q_EMIT menu();
    // While the screen is off KWin keeps the press that turns it on, so this one always turns it off.
    else if (said == decide::HomeButton::Pressed)
        lock(true);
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
