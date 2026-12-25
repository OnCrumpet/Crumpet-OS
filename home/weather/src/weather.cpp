#include "weather.h"
#include "clock.h"
#include <QCoreApplication>
#include <QLocale>

using namespace Qt::StringLiterals;

Weather::Weather(const QString &folder, const QString &country, const QString &zone, QObject *parent)
    : QObject(parent)
    , m_country(country)
    , m_zone(zone)
    , m_towns(folder + u"/places"_s, QLocale::languageToCode(QLocale().language()))
{
    connect(&m_choices, &Choices::changed, this, [this] { look(); });
    connect(&m_source, &Source::changed, this, &Weather::draw);
    // The hour moves on, and so does the day.
    m_tick.setInterval(60000);
    connect(&m_tick, &QTimer::timeout, this, [this] { look(); });
    m_tick.start();
    look();
}

void Weather::look(bool now)
{
    if (now)
        m_source.forgive();
    for (const Spot &spot : m_choices.spots())
        m_source.look(spot.lat, spot.lon);
    draw();
}

void Weather::rest(bool on)
{
    if (on) {
        m_tick.stop();
    } else if (!m_tick.isActive()) {
        m_tick.start();
        look();
    }
}

void Weather::draw()
{
    m_places.clear();
    for (const Spot &spot : m_choices.spots())
        m_places << drawn(spot);
    Q_EMIT changed();
}

QString Weather::landOf(const QString &country)
{
    const QLocale::Territory land = QLocale::codeToTerritory(country);
    const QString own = QLocale(QLocale().language(), land).nativeTerritoryName();
    // Qt knows its name only in a language that is spoken there, and in English.
    return QLocale(QLocale().language(), land).territory() == land && !own.isEmpty() ? own : QLocale::territoryToString(land);
}

/// The words are in words/, by the English ones.
static QString inWords(const QString &english)
{
    return english.isEmpty() ? QString() : QCoreApplication::translate("", english.toUtf8().constData());
}

QVariantMap Weather::drawn(const Spot &spot)
{
    const auto units = m_choices.units(m_country);
    const auto kept = m_source.kept(spot.lat, spot.lon);
    const QTimeZone zone(spot.zone.toLatin1());
    const QDateTime moment = QDateTime::currentDateTimeUtc();
    const QLocale here;
    const auto rain = [&](double millimetres) -> QString {
        if (millimetres < 0.1)
            return {};
        // 25.4 mm are an inch. Who thinks in Fahrenheit measures rain in inches.
        const double much = units.fahrenheit ? millimetres / 25.4 : millimetres;
        const int digits = units.fahrenheit ? 2 : much < 10 ? 1 : 0;
        return (units.fahrenheit ? tr("%1 in") : tr("%1 mm")).arg(here.toString(units.fahrenheit ? qMax(0.01, much) : much, 'f', digits));
    };
    const auto wind = [&](std::optional<double> metres) { return metres ? here.toString(forecast::windIn(*metres, units), 'f', 0) + u' ' + inWords(units.wind) : QString(); };
    const auto warm = [&](double celsius) { return here.toString(forecast::degrees(celsius, units)) + u'°'; };

    QVariantMap place{{u"name"_s, spot.name}, {u"about"_s, spot.region.isEmpty() || spot.region == spot.name ? landOf(spot.country) : spot.region}};
    const QDateTime there = moment.toTimeZone(zone.isValid() ? zone : QTimeZone::systemTimeZone());
    // The time is only worth a word where it is another one.
    place[u"time"_s] = there.offsetFromUtc() == moment.toLocalTime().offsetFromUtc() ? QString() : Clock::written(there.time());
    const auto now = forecast::now(kept.steps, moment);
    place[u"known"_s] = now.has_value();
    place[u"looking"_s] = m_source.looking(spot.lat, spot.lon);
    place[u"failed"_s] = m_source.failed(spot.lat, spot.lon);
    if (!now)
        return place;
    // Older than three hours: said, or someone would take it for fresh.
    if (kept.fetched.secsTo(moment) > 3 * 3600) {
        const QDateTime then = kept.fetched.toLocalTime();
        place[u"fetched"_s] = tr("From %1").arg(then.date() == moment.toLocalTime().date() ? Clock::written(then.time()) : here.dayName(then.date().dayOfWeek()) + u' ' + Clock::written(then.time()));
    }

    QVariantList hours, days;
    const auto all = forecast::hours(kept.steps, moment, 24);
    for (const auto &hour : all) {
        const QTime time = hour.at.toTimeZone(there.timeZone()).time();
        hours << QVariantMap{{u"time"_s, hours.isEmpty() ? tr("Now") : Clock::written(time, true)}, {u"sign"_s, forecast::signOf(hour.symbol)}, {u"says"_s, inWords(forecast::nameOf(hour.symbol))},
                             {u"warm"_s, warm(hours.isEmpty() ? now->warm : hour.warm)}, {u"rain"_s, rain(hour.rain)}};
    }
    double low = now->warm, high = now->warm;
    const auto next = forecast::days(kept.steps, moment, there.timeZone());
    for (const auto &day : next) {
        const bool today = days.isEmpty();
        if (today)
            low = qMin(low, day.low), high = qMax(high, day.high);
        QVariantList parts;
        std::optional<double> strongest;
        for (const auto &part : forecast::parts(kept.steps, moment, day.date, there.timeZone())) {
            const auto time = [&](const QDateTime &at) { return Clock::written(at.toTimeZone(there.timeZone()).time(), true); };
            if (part.wind)
                strongest = qMax(strongest.value_or(0), *part.wind);
            parts << QVariantMap{{u"time"_s, part.hours == 1 ? time(part.at) : tr("%1 to %2").arg(time(part.at), time(part.at.addSecs(part.hours * 3600)))}, {u"hour"_s, part.hours == 1},
                                 {u"sign"_s, forecast::signOf(part.symbol)}, {u"says"_s, inWords(forecast::nameOf(part.symbol))}, {u"high"_s, warm(part.high)},
                                 {u"low"_s, part.hours == 1 ? QString() : warm(part.low)}, {u"rain"_s, rain(part.rain)}, {u"wind"_s, wind(part.wind)}};
        }
        days << QVariantMap{{u"date"_s, day.date.toString(Qt::ISODate)}, {u"parts"_s, parts}, {u"wind"_s, wind(strongest)}, {u"name"_s, today ? tr("Today") : here.standaloneDayName(day.date.dayOfWeek(), QLocale::ShortFormat)}, {u"whole"_s, today ? tr("Today") : here.standaloneDayName(day.date.dayOfWeek())},
                            {u"sign"_s, forecast::signOf(day.symbol)}, {u"says"_s, inWords(forecast::nameOf(day.symbol))},
                            {u"low"_s, warm(today ? low : day.low)}, {u"high"_s, warm(today ? high : day.high)}, {u"rain"_s, rain(day.rain)}};
    }
    place[u"now"_s] = QVariantMap{{u"warm"_s, warm(now->warm)}, {u"sign"_s, forecast::signOf(now->symbol)}, {u"says"_s, inWords(forecast::nameOf(now->symbol))},
        {u"low"_s, warm(low)}, {u"high"_s, warm(high)},
        {u"wind"_s, wind(now->wind)},
        {u"damp"_s, now->damp ? here.toString(qRound(*now->damp)) + u'%' : QString()}, {u"rain"_s, next.isEmpty() ? QString() : rain(next.first().rain)}};
    place[u"hours"_s] = hours;
    place[u"days"_s] = days;
    return place;
}

QVariantList Weather::listed(const QList<Towns::Town> &towns)
{
    QVariantList list;
    for (const auto &town : towns) {
        const QString region = m_towns.regionOf(town), land = landOf(town.country);
        QStringList about;
        if (!region.isEmpty() && region != town.name)
            about << region;
        if (town.country != m_country || about.isEmpty())
            about << land;
        list << QVariantMap{{u"name"_s, town.name}, {u"about"_s, QLocale().createSeparatedList(about)},
            {u"spot"_s, QVariantMap{{u"name"_s, town.name}, {u"region"_s, region}, {u"country"_s, town.country}, {u"zone"_s, town.zone}, {u"lat"_s, town.lat}, {u"lon"_s, town.lon}}}};
    }
    return list;
}

QVariantList Weather::find(const QString &typed)
{
    return listed(m_towns.find(typed, 40));
}

QVariantList Weather::largest(const QString &country)
{
    return listed(m_towns.largest(country.isEmpty() ? m_country : country, m_zone, country.isEmpty() ? 12 : 60));
}

int Weather::add(const QVariantMap &from)
{
    const Spot spot{from[u"name"_s].toString(), from[u"region"_s].toString(), from[u"country"_s].toString(), from[u"zone"_s].toString(), from[u"lat"_s].toDouble(), from[u"lon"_s].toDouble()};
    auto spots = m_choices.spots();
    for (qsizetype i = 0; i < spots.size(); ++i)
        if (spots[i].lat == spot.lat && spots[i].lon == spot.lon)
            return int(i);
    QList<Spot> gone;
    if (spots.size() >= 8)
        gone << spots.takeLast();
    spots << spot;
    m_choices.setSpots(spots);
    for (const Spot &one : std::as_const(gone))
        m_source.forget(one.lat, one.lon);
    return int(spots.size()) - 1;
}

void Weather::remove(int index)
{
    auto spots = m_choices.spots();
    if (index < 0 || index >= spots.size())
        return;
    const Spot gone = spots.takeAt(index);
    // In this order: crumpet-clock looks here before it keeps an answer that was on its way.
    m_choices.setSpots(spots);
    m_source.forget(gone.lat, gone.lon);
}

void Weather::putFirst(int index)
{
    auto spots = m_choices.spots();
    if (index <= 0 || index >= spots.size())
        return;
    spots.move(index, 0);
    m_choices.setSpots(spots);
}
