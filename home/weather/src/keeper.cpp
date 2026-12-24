#include "keeper.h"
#include <QDBusConnection>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <ctime>

using namespace Qt::StringLiterals;

static QString place()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/crumpet-weather"_s;
}

Keeper::Keeper(QObject *parent)
    : QObject(parent)
{
    read();
    m_next.setSingleShot(true);
    m_next.setTimerType(Qt::PreciseTimer);
    connect(&m_next, &QTimer::timeout, this, &Keeper::look);
    m_open.setSingleShot(true);
    m_open.setInterval(1500);
    connect(&m_open, &QTimer::timeout, this, [] { QProcess::startDetached(u"crumpet-weather"_s, {u"--ringing"_s}); });
    m_enough.setSingleShot(true);
    m_enough.setInterval(10 * 60 * 1000);
    connect(&m_enough, &QTimer::timeout, this, [this] {
        for (const Rings &one : std::as_const(m_ringing))
            m_missed << QJsonObject{{u"kind"_s, one.kind}, {u"seconds"_s, one.seconds}, {u"minutes"_s, one.minutes}, {u"rang"_s, true}};
        quiet();
        save();
        tell();
    });
    connect(&m_source, &Source::changed, this, [this] {
        const QString now = glance();
        if (now != std::exchange(m_glance, now))
            Q_EMIT GlanceChanged(now);
    });
}

bool Keeper::serve()
{
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(u"/io/github/oncrumpet/clock"_s, this, QDBusConnection::ExportScriptableContents);
    if (!bus.registerService(u"io.github.oncrumpet.clock"_s))
        return false;
    look();
    return true;
}

bells::Moment Keeper::now()
{
    static const QString start = [] {
        QFile file(u"/proc/sys/kernel/random/boot_id"_s);
        return file.open(QIODevice::ReadOnly) ? QString::fromLatin1(file.readAll().trimmed()) : QString();
    }();
    // This clock also goes on while the device sleeps.
    timespec up;
    clock_gettime(CLOCK_BOOTTIME, &up);
    return {QDateTime::currentDateTime(), qint64(up.tv_sec) * 1000 + up.tv_nsec / 1000000, start};
}

void Keeper::read()
{
    QFile file(place() + u"/bells.json"_s);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const auto all = QJsonDocument::fromJson(file.readAll());
    for (const auto &one : all["alarms"_L1].toArray())
        if (bells::Alarm alarm; bells::fromJson(one.toObject(), alarm))
            m_alarms << alarm;
    for (const auto &one : all["timers"_L1].toArray())
        if (bells::Timer timer; bells::fromJson(one.toObject(), timer))
            m_timers << timer;
    m_missed = all["missed"_L1].toArray();
    for (const auto &alarm : std::as_const(m_alarms))
        m_last = qMax(m_last, alarm.id);
    for (const auto &timer : std::as_const(m_timers))
        m_last = qMax(m_last, timer.id);
}

void Keeper::save()
{
    const QString path = place() + u"/bells.json"_s;
    // Without a file nothing has to start with the device.
    if (m_alarms.isEmpty() && m_timers.isEmpty() && m_missed.isEmpty()) {
        QFile::remove(path);
        return;
    }
    QJsonArray alarms, timers;
    for (const auto &alarm : std::as_const(m_alarms))
        alarms << bells::toJson(alarm);
    for (const auto &timer : std::as_const(m_timers))
        timers << bells::toJson(timer);
    QDir().mkpath(place());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(QJsonObject{{u"alarms"_s, alarms}, {u"timers"_s, timers}, {u"missed"_s, m_missed}}).toJson()) < 0 || !file.commit())
        qWarning("The alarms could not be saved: %s", qPrintable(file.errorString()));
}

QString Keeper::State() const
{
    const auto moment = now();
    QJsonArray alarms, timers, ringing;
    for (const auto &alarm : m_alarms)
        alarms << bells::toJson(alarm);
    for (const auto &timer : m_timers)
        timers << QJsonObject{{u"id"_s, timer.id}, {u"seconds"_s, timer.seconds}, {u"left"_s, qMax(0, bells::leftOf(timer, moment))}};
    for (const Rings &one : m_ringing)
        ringing << QJsonObject{{u"id"_s, one.id}, {u"kind"_s, one.kind}, {u"seconds"_s, one.seconds}, {u"minutes"_s, one.minutes}};
    return QString::fromUtf8(QJsonDocument(QJsonObject{{u"alarms"_s, alarms}, {u"timers"_s, timers}, {u"ringing"_s, ringing}, {u"missed"_s, m_missed}}).toJson(QJsonDocument::Compact));
}

void Keeper::tell()
{
    Q_EMIT Changed(State());
}

/// Rings what is due, and waits for the next.
void Keeper::look()
{
    const auto moment = now();
    qint64 soonest = 20000; // The clock may be set, or the device may sleep: so never wait for long.
    bool news = false;
    for (qsizetype i = m_timers.size() - 1; i >= 0; --i) {
        const bells::Timer timer = m_timers[i];
        const qint64 left = bells::leftOf(timer, moment);
        if (left > 0) {
            soonest = qMin(soonest, left);
            continue;
        }
        news = true;
        m_timers.removeAt(i);
        if (left < -bells::late * 1000)
            m_missed << QJsonObject{{u"kind"_s, u"timer"_s}, {u"seconds"_s, timer.seconds}};
        else
            ring({u"timer"_s, timer.id, timer.seconds, 0, moment.wall});
    }
    for (bells::Alarm &alarm : m_alarms) {
        if (!alarm.on)
            continue;
        const QDateTime next = bells::nextOf(alarm, moment.wall);
        if (!alarm.next.isValid()) {
            alarm.next = next;
            news = true;
        }
        const qint64 left = moment.wall.msecsTo(alarm.next);
        if (left > 0) {
            // The clock or the time zone was changed: it is the hour that counts, not the moment.
            if (alarm.next != next) {
                alarm.next = next;
                news = true;
            }
            soonest = qMin(soonest, qMax(1, moment.wall.msecsTo(alarm.next)));
            continue;
        }
        news = true;
        if (left < -bells::late * 1000)
            m_missed << QJsonObject{{u"kind"_s, u"alarm"_s}, {u"minutes"_s, alarm.minutes}};
        else
            ring({u"alarm"_s, alarm.id, 0, alarm.minutes, moment.wall});
        alarm.on = !alarm.days.isEmpty();
        alarm.next = alarm.on ? next : QDateTime();
        if (alarm.on)
            soonest = qMin(soonest, qMax(1, moment.wall.msecsTo(next)));
    }
    if (news) {
        save();
        tell();
    }
    m_next.start(int(soonest));
}

void Keeper::ring(const Rings &what)
{
    m_ringing << what;
    m_chime.start();
    m_enough.start();
    m_open.start();
}

void Keeper::quiet()
{
    m_ringing.clear();
    m_chime.stop();
    m_open.stop();
    m_enough.stop();
}

void Keeper::Time(int seconds)
{
    if (seconds < 1 || seconds > 24 * 3600 || m_timers.size() >= 20)
        return;
    const auto moment = now();
    m_timers << bells::Timer{fresh(), seconds, moment.wall.addSecs(seconds), moment.up + seconds * 1000LL, moment.start};
    save();
    tell();
    look();
}

void Keeper::Wake(const QString &said)
{
    bells::Alarm alarm;
    if (!bells::fromJson(QJsonDocument::fromJson(said.toUtf8()).object(), alarm))
        return;
    alarm.next = {}; // From now on, not from when it was last looked at.
    const auto same = std::find_if(m_alarms.begin(), m_alarms.end(), [&](const auto &one) { return one.id == alarm.id; });
    if (same != m_alarms.end()) {
        *same = alarm;
    } else if (m_alarms.size() < 20) {
        alarm.id = fresh();
        m_alarms << alarm;
    }
    std::sort(m_alarms.begin(), m_alarms.end(), [](const auto &a, const auto &b) { return std::pair(a.minutes, a.id) < std::pair(b.minutes, b.id); });
    save();
    look();
    tell();
}

void Keeper::Remove(int id)
{
    m_alarms.removeIf([id](const auto &one) { return one.id == id; });
    m_timers.removeIf([id](const auto &one) { return one.id == id; });
    save();
    tell();
    look();
}

void Keeper::Stop()
{
    quiet();
    tell();
}

void Keeper::Later()
{
    if (m_ringing.isEmpty())
        return;
    quiet();
    Time(300);
}

void Keeper::Told()
{
    if (m_missed.isEmpty())
        return;
    m_missed = {};
    save();
    tell();
}

QString Keeper::glance()
{
    const auto spots = m_choices.spots();
    if (!m_choices.onHome() || spots.isEmpty())
        return {};
    const Spot &spot = spots.first();
    const auto is = forecast::now(m_source.kept(spot.lat, spot.lon).steps, QDateTime::currentDateTimeUtc());
    if (!is)
        return {};
    // The home screen has the names in the person's language, by the English ones.
    const auto country = QLocale::territoryToCode(QLocale::system().territory());
    return QString::fromUtf8(QJsonDocument(QJsonObject{{u"sign"_s, forecast::signOf(is->symbol)}, {u"warm"_s, forecast::degrees(is->warm, m_choices.units(country))},
        {u"says"_s, forecast::nameOf(is->symbol)}, {u"place"_s, spot.name}}).toJson(QJsonDocument::Compact));
}

QString Keeper::Glance()
{
    m_choices.readAgain();
    if (const auto spots = m_choices.spots(); m_choices.onHome() && !spots.isEmpty())
        m_source.look(spots.first().lat, spots.first().lon);
    return m_glance = glance();
}
