#include "corner.h"
#include "apps.h"
#include "playing.h"
#include "windows.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QJsonDocument>
#include <QJsonObject>

using namespace Qt::StringLiterals;

Corner::Corner(Windows *windows, Apps *apps, Playing *playing, std::function<bool()> grown, QObject *parent)
    : QObject(parent)
    , m_windows(windows)
    , m_apps(apps)
    , m_playing(playing)
    , m_grown(std::move(grown))
    , m_settings(u"crumpet-home"_s, u"settings"_s)
{
    connect(windows, &Windows::smallWanted, this, &Corner::enlarge);
    connect(windows, &Windows::smallWent, this, [this] { become({}); });
    // A child may open the same app anew, or come to it.
    connect(windows, &Windows::changed, this, [this] {
        if (!m_put.isEmpty() && (!m_windows->isThere(m_put) || m_windows->front() == m_put))
            release();
    });
    // KWin's script did not answer, as in a session without it. Then nothing has become small.
    m_late.setSingleShot(true);
    m_late.setInterval(6000);
    connect(&m_late, &QTimer::timeout, this, [this] { Placed(m_window, false); });
}

void Corner::open()
{
    QDBusConnection::sessionBus().registerObject(u"/io/github/oncrumpet/home/corner"_s, this, QDBusConnection::ExportScriptableSlots);
    ring(); // The home screen may have stopped by itself and left one small.
}

QVariantMap Corner::now() const
{
    return m_window.isEmpty() ? QVariantMap() : m_windows->aboutWindow(m_window);
}

void Corner::become(const QString &window)
{
    m_window = window;
    m_late.stop();
    m_waits = false;
    m_then.clear();
    m_leaves = m_goesOn = m_thenGoesOn = m_frontGoesOn = m_heard = false;
    m_windows->setSmall(window);
    m_name = now().value(u"name"_s).toString();
    settle();
    ring();
    Q_EMIT changed();
}

void Corner::settle()
{
    const Whose whose = m_window.isEmpty() ? Whose() : m_windows->whose(m_window);
    m_playing->setSmall(whose);
    m_hush.only(m_window.isEmpty() ? m_silent : m_heard ? Whose() : whose);
}

void Corner::begin(const QString &window)
{
    if (!m_grown() || window.isEmpty() || window == m_window || m_windows->aboutWindow(window).isEmpty())
        return;
    const bool front = window == m_windows->front();
    // Nobody knows why one that is not in front has stopped, but somebody wants to see it now.
    const bool goesOn = !front || m_playing->playsFor(m_windows->whose(window));
    const bool frontGoesOn = !front && m_playing->playsFor(m_windows->whose(m_windows->front()));
    become(window);
    m_leaves = front;
    m_goesOn = goesOn;
    m_frontGoesOn = frontGoesOn;
    m_waits = true;
    m_late.start();
}

void Corner::swap()
{
    const QString small = m_window, front = m_windows->front();
    if (small.isEmpty() || m_waits)
        return;
    if (front.isEmpty()) {
        enlarge();
        return;
    }
    const bool goesOn = m_playing->playsFor(m_windows->whose(small));
    begin(front);
    if (m_window == front) {
        m_then = small;
        m_thenGoesOn = goesOn;
    }
}

void Corner::enlarge()
{
    const QString window = m_window;
    if (window.isEmpty())
        return;
    const Whose whose = m_windows->whose(window);
    become({});
    m_windows->goTo(window);
    m_playing->letOnly(whose); // Two at once was for a small one.
}

void Corner::move()
{
    m_settings.setValue(u"corner"_s, after(m_settings.value(u"corner"_s).toString()));
    ring();
}

void Corner::close()
{
    if (!m_window.isEmpty())
        m_windows->closeApp(m_window);
}

void Corner::end()
{
    if (m_window.isEmpty())
        return;
    // Behind the others it would be heard, and nobody could see what that is. Not every app can be asked to stop.
    m_put = m_window;
    m_silent = m_windows->whose(m_window);
    m_playing->stop(m_silent);
    become({});
}

void Corner::back()
{
    if (m_grown())
        release();
}

void Corner::release()
{
    if (m_put.isEmpty())
        return;
    m_put.clear();
    m_silent = {};
    settle();
}

void Corner::setHeard(bool heard)
{
    if (heard == m_heard || m_window.isEmpty())
        return;
    m_heard = heard;
    settle();
    Q_EMIT changed();
}

QString Corner::after(const QString &spot)
{
    static const QStringList all{u"bottom right"_s, u"bottom left"_s, u"top left"_s, u"top right"_s};
    return all[(qMax(0, all.indexOf(spot)) + 1) % all.size()];
}

/// A script in KWin cannot be called, but it can have a shortcut, and that needs no key.
void Corner::ring()
{
    auto call = QDBusMessage::createMethodCall(u"org.kde.kglobalaccel"_s, u"/component/kwin"_s, u"org.kde.kglobalaccel.Component"_s, u"invokeShortcut"_s);
    call << u"crumpet-corner"_s;
    QDBusConnection::sessionBus().asyncCall(call);
}

QString Corner::Place() const
{
    return QString::fromUtf8(QJsonDocument(QJsonObject{{u"window"_s, m_window}, {u"spot"_s, m_settings.value(u"corner"_s, u"bottom right"_s).toString()}}).toJson(QJsonDocument::Compact));
}

void Corner::Placed(const QString &window, bool fits)
{
    if (!m_waits || window != m_window)
        return;
    const QString then = m_then, name = m_name;
    // Somebody may have gone somewhere else meanwhile.
    const bool still = window == m_windows->front();
    const bool leaves = m_leaves && still, goesOn = m_goesOn, thenGoesOn = m_thenGoesOn, frontGoesOn = m_frontGoesOn;
    const Whose whose = m_windows->whose(window);
    m_late.stop();
    m_waits = false;
    m_windows->smallCame();
    if (!fits) {
        // Behind the others, where it was before, it had stopped.
        if (!still)
            m_playing->stop(whose);
        become({});
        begin(then); // What was small is so again.
        Q_EMIT refused(name);
        return;
    }
    // Only now, when it is small: an app that sees that it is still there need not stop.
    if (!then.isEmpty() && still)
        m_windows->goTo(then);
    else if (leaves) {
        m_windows->goHome();
        Q_EMIT room(name);
    }
    // Others stop all the same when they lose the front, or did long ago.
    if (goesOn)
        m_playing->goOn(whose);
    if (thenGoesOn && still)
        m_playing->goOn(m_windows->whose(then));
    if (frontGoesOn)
        m_playing->goOn(m_windows->whose(m_windows->front()));
}
