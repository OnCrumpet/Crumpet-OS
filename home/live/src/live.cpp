#include "live.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDateTime>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimeZone>
#include <ctime>
#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

static QString folder(QStandardPaths::StandardLocation where) { return QStandardPaths::writableLocation(where) + u"/crumpet-live"_s; }
static QString cache() { return folder(QStandardPaths::GenericCacheLocation); }
/// Seconds that also count while the device sleeps, and that no setting of the clock changes.
static qint64 passed()
{
    timespec now{};
    ::clock_gettime(CLOCK_BOOTTIME, &now);
    return now.tv_sec;
}
static qint64 clockNow() { return QDateTime::currentMSecsSinceEpoch(); }

Live::Live(QObject *parent) : QObject(parent), m_channels(folder(QStandardPaths::GenericDataLocation), cache())
{
    refill();
    connect(&m_receiver, &Receiver::trouble, this, [this](Receiver::Trouble what) {
        m_busy.stop();
        // There is one tuner, and the guide can wait. Until it has let go there is nothing to complain of.
        if (what != Receiver::Busy) {
            say(what);
        } else {
            m_busy.start();
            auto call = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, u"org.freedesktop.systemd1.Manager"_s, u"StopUnit"_s);
            QDBusConnection::sessionBus().asyncCall(call << u"crumpet-live-guide.service"_s << u"replace"_s);
        }
    });
    connect(&m_receiver, &Receiver::news, this, [this](const News &news) {
        if (m_searching) {
            m_channels.found(news);
            Q_EMIT searchChanged();
        } else if (m_channels.learn(news)) {
            refill();
        }
        ++m_news;
        Q_EMIT newsChanged();
    });
    connect(&m_receiver, &Receiver::searching, this, [this](int at, int count) {
        if (!m_searching)
            return;
        m_progress = count ? double(at) / count : 1;
        if (at == count) {
            m_searching = false;
            m_receiver.rest();
            const bool good = m_channels.finish();
            refill();
            Q_EMIT searchChanged();
            Q_EMIT searched(good && !m_shown.isEmpty());
        } else {
            Q_EMIT searchChanged();
        }
    });
    m_busy.setSingleShot(true);
    m_busy.setInterval(4s);
    connect(&m_busy, &QTimer::timeout, this, [this] { say(Receiver::Busy); });
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, [this] {
        // Coming back begins anew then, or stays paused.
        if (m_left)
            m_wasPaused ? beResting() : rest();
        else if (!m_paused || !failing())
            toLive();
    });
    m_looks.setInterval(500);
    connect(&m_looks, &QTimer::timeout, this, [this] {
        forget();
        look();
    });
    m_minute.setInterval(60s);
    connect(&m_minute, &QTimer::timeout, this, [this] {
        ++m_news;
        Q_EMIT newsChanged();
    });
    m_minute.start();
    const auto plug = [this] {
        if (const bool is = m_shown.isEmpty() && Tuner::plugged(); is != m_plugged) {
            m_plugged = is;
            Q_EMIT pluggedChanged();
        }
    };
    m_plug.setInterval(1500);
    connect(&m_plug, &QTimer::timeout, this, plug);
    m_plug.start();
    plug();
}

Live::~Live()
{
    setAwake(false);
    m_channels.saveGuide();
    if (m_store)
        m_store->close();
}

void Live::setPicture(Picture *picture)
{
    m_picture = picture;
    connect(picture, &Picture::seenChanged, this, [this] {
        if (m_picture->seen()) {
            m_failed = 0;
            if (m_trouble == "unplayable"_L1)
                setTrouble({});
        }
        Q_EMIT changed();
    });
    // The stream had a hole, or a file could not be read. What is live goes on.
    connect(picture, &Picture::ended, this, [this] {
        if (!m_store)
            return;
        // Nothing came of it three times: that is no hole. It may still be better later, so it goes on trying.
        const bool hopeless = !m_picture->seen() && ++m_failed >= 3;
        if (hopeless && m_trouble.isEmpty())
            setTrouble(u"unplayable"_s);
        m_retry.start(hopeless ? 3000 : 500);
    });
}

QVariantList Live::everyChannel() const
{
    QVariantList list;
    for (const Channel &one : m_channels.all())
        if (!one.service.encrypted && !one.service.hidden)
            list << QVariantMap{{u"id"_s, one.id()}, {u"number"_s, one.number()}, {u"name"_s, one.name()}, {u"favourite"_s, one.favourite}, {u"away"_s, one.away}};
    return list;
}

void Live::refill()
{
    const QString id = m_shown.value(m_at).toMap()[u"id"_s].toString();
    m_shown.clear();
    int at = -1;
    for (const Channel &one : m_channels.shown()) {
        if (one.id() == id)
            at = int(m_shown.size());
        m_shown << QVariantMap{{u"id"_s, one.id()}, {u"number"_s, one.number()}, {u"name"_s, one.name()}, {u"radio"_s, one.service.radio}, {u"favourite"_s, one.favourite}};
    }
    const int before = std::exchange(m_at, at);
    Q_EMIT channelsChanged();
    Q_EMIT atChanged();
    // The one that is on was put away: the next one takes its place.
    if (at < 0 && m_store) {
        if (m_shown.isEmpty())
            stop();
        else
            watch(qBound(0, before, int(m_shown.size()) - 1));
    }
}

void Live::say(Receiver::Trouble what)
{
    static const char *const names[] = {"", "tuner", "busy", "other", "signal", "encrypted"};
    setTrouble(QLatin1StringView(names[what]));
}

void Live::setTrouble(const QString &what)
{
    if (std::exchange(m_trouble, what) != what)
        Q_EMIT troubleChanged();
}

/// Also when the TV was only turned off, which pauses, or when the device slept meanwhile.
bool Live::forgotten() const { return m_paused && passed() - m_pausedAt >= patience; }

void Live::forget()
{
    if (!forgotten())
        return;
    beResting();
}

void Live::beResting()
{
    rest();
    m_resting = true;
    Q_EMIT pausedChanged();
}

void Live::begin()
{
    const QString last = QSettings(u"crumpet-live"_s).value("last").toString();
    const auto shown = m_channels.shown();
    int at = 0;
    for (int i = 0; i < shown.size(); ++i)
        if (shown[i].id() == last)
            at = i;
    watch(at);
}

void Live::watchId(const QString &id)
{
    for (int i = 0; i < m_shown.size(); ++i)
        if (m_shown[i].toMap()[u"id"_s] == id)
            watch(i);
}

void Live::watch(int at)
{
    if (m_searching || at < 0 || at >= m_shown.size() || (at == m_at && m_store && m_isLive && !m_paused))
        return;
    m_at = at;
    m_on = true;
    Q_EMIT atChanged();
    QSettings(u"crumpet-live"_s).setValue("last", m_shown[at].toMap()[u"id"_s]);
    start();
}

void Live::step(int by)
{
    const int count = int(m_shown.size());
    if (count > 1 && m_on)
        watch((m_at + by + count) % count);
}

bool Live::type(const QString &number)
{
    const int at = Channels::find(m_channels.shown(), number);
    watch(at);
    return at >= 0;
}

void Live::start()
{
    if (!m_picture || m_at < 0)
        return;
    // Someone is elsewhere, and is not to hear it from there. It begins when they are back.
    if (m_left)
        return rest();
    if (std::exchange(m_hold, false))
        return beResting(); // The TV was turned off while it looked for channels.
    const auto before = m_store;
    const QString id = m_shown[m_at].toMap()[u"id"_s].toString();
    for (const Channel &one : m_channels.all()) {
        if (one.id() != id)
            continue;
        // A thirtieth of the memory, which is about half a minute of HD on a small device. On the disk half
        // an hour of the most that one channel can be, and never more than a quarter of what is free.
        const qint64 memory = qBound(qint64(32) << 20, qint64(::sysconf(_SC_PHYS_PAGES)) * ::sysconf(_SC_PAGESIZE) / 30, qint64(160) << 20);
        const QStorageInfo disk(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation));
        m_store = std::make_shared<Store>(memory, cache(), qMin<qint64>(4'500'000'000, disk.bytesAvailable() / 4));
        m_atsc = one.place.system == "ATSC"_L1;
        m_receiver.watch(one.place, one.service.program, m_store);
        break;
    }
    m_failed = 0;
    setTrouble({});
    m_isLive = true;
    show(0);
    if (before)
        m_picture->letGo(before);
    m_looks.start();
}

/// The picture goes on from here.
void Live::show(qint64 place)
{
    m_retry.stop();
    m_picture->show(m_store, place, m_atsc);
    if (m_paused || m_resting) {
        m_paused = m_resting = false;
        Q_EMIT pausedChanged();
    }
    look();
    Q_EMIT changed();
}

void Live::stop()
{
    m_on = m_hold = false;
    rest();
}

void Live::rest()
{
    m_retry.stop();
    m_receiver.rest();
    if (m_picture)
        m_picture->clear();
    if (m_store && m_picture)
        m_picture->letGo(m_store);
    m_store.reset();
    m_looks.stop();
    m_busy.stop();
    m_paused = m_resting = false;
    m_isLive = true;
    m_behind = 0;
    setAwake(false);
    m_channels.saveGuide();
    Q_EMIT pausedChanged();
    Q_EMIT behindChanged();
    Q_EMIT changed();
}

void Live::pause(bool is)
{
    if (m_left && !is) {
        m_wasPaused = m_hold = false; // when they are back
        return;
    }
    if (m_searching)
        m_hold = is;
    if (!is) {
        m_hold = false;
        forget();
        if (m_resting)
            return start();
    }
    if (!m_store || !m_picture || is == m_paused)
        return;
    if (!is && failing())
        return toLive(); // There is nothing that could go on, and it was not tried meanwhile.
    m_paused = is;
    if (is) {
        m_pausedAt = passed();
        m_isLive = false;
        m_store->setLong(true);
    }
    m_picture->setPaused(is);
    Q_EMIT pausedChanged();
    look();
    Q_EMIT changed();
}

void Live::jump(int seconds)
{
    if (!m_store || !m_picture || !m_picture->seen())
        return;
    const qint64 to = m_store->timeAt(m_picture->place()) + seconds * 1000LL;
    if (to > m_store->timeAt(m_store->end()) - 2000) {
        if (!m_isLive)
            toLive();
        return;
    }
    m_isLive = false;
    m_store->setLong(true);
    show(m_store->placeAt(to));
}

void Live::toLive()
{
    if (!m_store || !m_picture)
        return;
    m_isLive = true;
    // A little before the end, so that there is something to begin with.
    const qint64 from = m_store->placeAt(m_store->timeAt(m_store->end()) - 1500);
    show(from);
    m_store->setLong(false);
}

void Live::leave()
{
    if (m_left)
        return;
    m_left = true;
    m_wasPaused = m_paused || m_resting;
    if (m_store && m_picture->seen())
        pause(true);
    else if (m_store && m_wasPaused)
        beResting(); // There is nothing to go on with.
    else if (m_store)
        rest();
}

void Live::comeBack()
{
    if (!m_left)
        return;
    m_left = false;
    m_channels.readGuide();
    // Also without a new guide: how the time is written may have been changed meanwhile.
    ++m_news;
    Q_EMIT newsChanged();
    if (!m_on || (m_resting && m_wasPaused))
        return;
    forget();
    if (!m_store)
        start();
    else if (!m_wasPaused)
        pause(false);
}

void Live::look()
{
    if (!m_store || !m_picture)
        return;
    int behind = 0;
    if (!m_isLive)
        behind = qMax(1, int((m_store->timeAt(m_store->end()) - m_store->timeAt(m_picture->place())) / 1000));
    if (behind != m_behind) {
        m_behind = behind;
        Q_EMIT behindChanged();
    }
    setAwake(!m_paused && m_trouble.isEmpty());
}

void Live::setAwake(bool is)
{
    if (is == m_awake)
        return;
    m_awake = is;
    const QString name = u"org.freedesktop.ScreenSaver"_s;
    auto call = QDBusMessage::createMethodCall(name, u"/ScreenSaver"_s, name, is ? u"Inhibit"_s : u"UnInhibit"_s);
    if (is) {
        const QDBusReply<uint> reply = QDBusConnection::sessionBus().call(call << u"Live TV"_s << tr("Showing television"), QDBus::Block, 1000);
        m_ticket = reply.isValid() ? reply.value() : 0;
    } else if (m_ticket) {
        QDBusConnection::sessionBus().asyncCall(call << m_ticket);
    }
}

void Live::search(bool everywhere)
{
    stop();
    m_channels.begin();
    setTrouble({}); // Whoever tries again is told again, also of the same.
    m_searching = true;
    m_progress = 0;
    Q_EMIT searchChanged();
    // The time zone says where the device is. The language does not: many Germans have it in English.
    auto country = QTimeZone::systemTimeZone().territory();
    if (country == QLocale::AnyTerritory)
        country = QLocale::system().territory();
    m_receiver.search(country, everywhere);
}

void Live::stopSearch()
{
    if (!m_searching)
        return;
    m_searching = m_hold = false;
    m_receiver.rest();
    Q_EMIT searchChanged();
}

void Live::fetchGuide(const std::function<void()> &then)
{
    connect(&m_receiver, &Receiver::searching, this, [this, then](int at, int count) {
        if (at == count) {
            m_channels.saveGuide();
            then();
        }
    });
    connect(&m_receiver, &Receiver::trouble, this, [then](Receiver::Trouble what) {
        if (what != Receiver::None)
            then(); // Somebody watches. The next time will do.
    });
    if (m_channels.places().isEmpty())
        then();
    else
        m_receiver.search(QLocale::AnyTerritory, false, m_channels.places());
}

void Live::setFavourite(const QString &id, bool is)
{
    m_channels.setFavourite(id, is);
    refill();
}

void Live::setAway(const QString &id, bool is)
{
    m_channels.setAway(id, is);
    refill();
}

static QVariantMap asMap(const Programme &one)
{
    return {{u"start"_s, double(one.start)}, {u"end"_s, double(one.end())}, {u"title"_s, one.title}, {u"about"_s, one.about}};
}

QVariantList Live::guide(const QString &id, double from, double to) const
{
    QVariantList list;
    for (const Programme &one : m_channels.guide(id, qint64(from), qint64(to)))
        list << asMap(one);
    return list;
}

QVariantList Live::nowAndNext(const QString &id) const
{
    const qint64 now = clockNow() / 1000 - m_behind;
    QVariantList list;
    const auto all = m_channels.guide(id, now, now + 86400);
    if (all.isEmpty() || all.first().start > now)
        list << QVariantMap{};
    for (int i = 0; i < all.size() && list.size() < 2; ++i)
        list << asMap(all[i]);
    return list;
}

QString Live::title() const
{
    const auto channel = m_shown.value(m_at).toMap();
    const QString on = nowAndNext(channel[u"id"_s].toString()).value(0).toMap()[u"title"_s].toString();
    return on.isEmpty() ? channel[u"name"_s].toString() : channel[u"name"_s].toString() + u" · "_s + on;
}

QString Live::clock(double seconds) const
{
    const QString usual = QLocale().timeFormat(QLocale::ShortFormat);
    const bool halves = usual.contains(u"AP"_s, Qt::CaseInsensitive);
    // The home screen's own choice, in its settings. The app for the weather reads it the same way.
    const QSettings home(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-home/settings.conf"_s, QSettings::IniFormat);
    const bool half = home.value("half-days", halves).toBool();
    return QLocale().toString(QDateTime::fromSecsSinceEpoch(qint64(seconds)).time(), half == halves ? usual : half ? u"h:mm AP"_s : u"HH:mm"_s);
}

QString Live::day(double seconds) const
{
    const QDate day = QDateTime::fromSecsSinceEpoch(qint64(seconds)).date();
    const qint64 away = QDate::currentDate().daysTo(day);
    return away == 0 ? tr("Today") : away == 1 ? tr("Tomorrow") : QLocale().standaloneDayName(day.dayOfWeek());
}
