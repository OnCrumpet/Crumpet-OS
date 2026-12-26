#include "corner.h"
#include "apps.h"
#include "decide.h"
#include "playing.h"
#include "windows.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>
#include <utility>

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
    connect(windows, &Windows::changed, this, [this] {
        keeper();
        const QString front = m_windows->front();
        // A child may open the same app anew. One that comes by itself while nobody has the TV stays silent.
        // So does one that a child may not have, in the moment before it leaves the front.
        if (const Whose its = m_windows->whose(front); !m_nobody && !m_silent.nobody() && m_silent.has(its.app, its.unit) && !m_windows->aboutWindow(front).isEmpty())
            release();
        if (m_large.isEmpty() || (!m_there && front != m_large))
            return;
        m_there = front == m_large;
        if (!m_there) {
            m_playing->rest(m_windows->whose(m_large));
            m_large.clear();
        }
    });
    // The browser has one window, for each website that has a tile too. The page in the corner would go without a word,
    // unless the browser has said that it can keep it.
    apps->setMayStart([this](const QString &id, const QString &name) {
        const QVariantMap small = now();
        if (m_mayKeep || !decide::takesWindowOf(id, small.value(u"id"_s).toString()))
            return true;
        Q_EMIT wouldEnd(name, small.value(u"name"_s).toString());
        return false;
    });
    // KWin's script did not answer, as in a session without it. Then nothing has become small.
    m_late.setSingleShot(true);
    m_late.setInterval(16000); // The script gives up after twelve seconds, on a slow device a little later.
    connect(&m_late, &QTimer::timeout, this, [this] { Placed(m_window, u"late"_s); });
    m_slow.setSingleShot(true);
    m_slow.setInterval(2000);
    connect(&m_slow, &QTimer::timeout, this, [this] { Q_EMIT slow(m_name); });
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
    m_mayKeep = !window.isEmpty() && window == m_keeper; // It says so again, but somebody may be faster.
    m_late.stop();
    m_slow.stop();
    if (std::exchange(m_waits, false))
        Q_EMIT waited();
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

bool Corner::may(const QString &window) const
{
    // What plays there is locked in with a line to the speakers of its own, so nobody could tell whose sound it
    // is and keep it silent. And a small radio that is silent would be of no use.
    static const QStringList never{u"io.github.oncrumpet.radio"_s, u"io.github.oncrumpet.cast"_s};
    return !never.contains(m_windows->aboutWindow(window).value(u"id"_s).toString());
}

void Corner::begin(const QString &window)
{
    if (!m_grown() || !may(window) || window.isEmpty() || window == m_window || m_windows->aboutWindow(window).isEmpty())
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
    m_slow.start();
}

void Corner::swap()
{
    const QString small = m_window, front = m_windows->front();
    if (small.isEmpty() || m_waits)
        return;
    if (front.isEmpty() || !may(front)) {
        enlarge();
        return;
    }
    const bool goesOn = m_playing->playsFor(m_windows->whose(small));
    const bool heard = m_heard;
    begin(front);
    if (m_window == front) {
        m_heardBefore = heard;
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
    m_enlarged = window;
    become({});
    m_windows->goTo(window);
    m_playing->letOnly(whose); // Two at once was for a small one.
}

void Corner::Keeps(const QString &what)
{
    // What it says may arrive before its window is large, or after that.
    const QString its = m_window.isEmpty() ? m_enlarged : m_window;
    if (!decide::takesWindowOf(u"io.github.oncrumpet.browser"_s, m_windows->aboutWindow(its).value(u"id"_s).toString()))
        return;
    // It may do so already while its window is still small.
    m_mayKeep = (what == "can"_L1 || what == "keeps"_L1) && its == m_window;
    m_keeper = what == "keeps"_L1 ? its : QString();
    m_keeperLarge = !m_keeper.isEmpty() && m_windows->front() == m_keeper;
    Q_EMIT changed();
}

/// Somebody leaves the window that has a small picture in it: that one is to go on, so the whole window gets small.
void Corner::keeper()
{
    if (m_keeper.isEmpty())
        return;
    if (m_windows->whose(m_keeper).nobody()) { // It has gone.
        m_keeper.clear();
        m_keeperLarge = false;
        Q_EMIT changed();
        return;
    }
    const QString front = m_windows->front();
    // Not for a window of its own, such as one to choose a file in.
    const Whose its = m_windows->whose(front);
    const bool large = front == m_keeper || (m_keeperLarge && !its.nobody() && m_windows->whose(m_keeper).has(its.app, its.unit));
    if (large == m_keeperLarge)
        return;
    m_keeperLarge = large;
    if (!large && m_window.isEmpty() && !m_nobody)
        begin(m_keeper);
    Q_EMIT changed();
}

void Corner::steer()
{
    QProcess::startDetached(u"crumpet-browser"_s, {u"--small-picture"_s});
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

void Corner::goAhead()
{
    m_apps->goAhead();
}

void Corner::setAtHome(const QRectF &place)
{
    if (place == m_atHome)
        return;
    m_atHome = place;
    Q_EMIT atHomeChanged();
    if (!m_window.isEmpty())
        ring();
}

void Corner::rest()
{
    m_goesOn = m_thenGoesOn = m_frontGoesOn = false;
    m_playing->rest();
}

void Corner::end()
{
    rest();
    m_nobody = true;
    // The browser's own small picture may be heard too, and its media controls only reach the large page. This is
    // called more than once, and what is silent already stays so.
    const QString its = m_window.isEmpty() && m_silent.nobody() ? m_keeper : m_window;
    if (its.isEmpty())
        return;
    // Behind the others it would be heard, and nobody could see what that is. Not every app can be asked to stop.
    m_silent = m_windows->whose(its);
    m_playing->stop(m_silent);
    if (m_window.isEmpty())
        settle();
    else
        become({});
}

void Corner::back()
{
    m_nobody = false;
    if (m_grown())
        release();
}

void Corner::release()
{
    if (m_silent.nobody())
        return;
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
    QJsonObject its{{u"window"_s, m_window}, {u"spot"_s, m_settings.value(u"corner"_s, u"bottom right"_s).toString()}};
    if (!m_atHome.isEmpty())
        its[u"at"_s] = QJsonArray{m_atHome.x(), m_atHome.y(), m_atHome.width(), m_atHome.height()};
    return QString::fromUtf8(QJsonDocument(its).toJson(QJsonDocument::Compact));
}

void Corner::Placed(const QString &window, const QString &how)
{
    if (!m_waits || window != m_window)
        return;
    const QString then = m_then, name = m_name;
    // Somebody may have gone somewhere else meanwhile.
    const bool still = window == m_windows->front();
    const bool leaves = m_leaves && still, goesOn = m_goesOn, thenGoesOn = m_thenGoesOn, frontGoesOn = m_frontGoesOn;
    const Whose whose = m_windows->whose(window);
    m_late.stop();
    m_slow.stop();
    m_waits = false;
    Q_EMIT waited();
    m_windows->smallCame();
    // Places are not changed any more then, and nobody sees the one that was small.
    if (!then.isEmpty() && !still && m_windows->front() != then)
        m_playing->stop(m_windows->whose(then));
    if (how != "small"_L1) {
        // Behind the others, where it was before, it had stopped.
        if (!still)
            m_playing->stop(whose);
        const bool heard = m_heardBefore;
        become({});
        if (still && !then.isEmpty()) { // What was small is so again, as it was.
            begin(then);
            m_goesOn = thenGoesOn;
            setHeard(heard);
        }
        if (how == "cannot"_L1)
            Q_EMIT refused(name);
        else
            Q_EMIT late(name);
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
    // The front may still be told to be the one that is small now.
    m_large = !then.isEmpty() && still ? then : still ? QString() : m_windows->front();
    m_there = m_large == m_windows->front();
    if (m_large.isEmpty())
        return;
    if (m_large == then ? thenGoesOn : frontGoesOn)
        m_playing->goOn(m_windows->whose(m_large));
    // Something may have played behind both, such as the radio.
    if (m_large == then)
        m_playing->letOnly(m_windows->whose(then));
}
