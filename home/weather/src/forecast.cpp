#include "forecast.h"
#include <QTimeZone>
#include <QLocale>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace forecast {

static std::optional<double> number(const QJsonValue &value)
{
    return value.isDouble() ? std::optional(value.toDouble()) : std::nullopt;
}

QList<Step> read(const QByteArray &json)
{
    QList<Step> steps;
    const auto series = QJsonDocument::fromJson(json)["properties"_L1]["timeseries"_L1].toArray();
    for (const auto &one : series) {
        Step step;
        step.at = QDateTime::fromString(one["time"_L1].toString(), Qt::ISODate);
        const auto data = one["data"_L1], is = data["instant"_L1]["details"_L1];
        step.warm = number(is["air_temperature"_L1]);
        if (!step.at.isValid() || !step.warm)
            continue;
        step.wind = number(is["wind_speed"_L1]);
        step.damp = number(is["relative_humidity"_L1]);
        const auto next = data["next_1_hours"_L1], later = data["next_6_hours"_L1];
        step.symbol1 = next["summary"_L1]["symbol_code"_L1].toString();
        step.symbol6 = later["summary"_L1]["symbol_code"_L1].toString();
        step.rain1 = number(next["details"_L1]["precipitation_amount"_L1]);
        step.rain6 = number(later["details"_L1]["precipitation_amount"_L1]);
        step.low6 = number(later["details"_L1]["air_temperature_min"_L1]);
        step.high6 = number(later["details"_L1]["air_temperature_max"_L1]);
        steps << step;
    }
    std::sort(steps.begin(), steps.end(), [](const Step &a, const Step &b) { return a.at < b.at; });
    return steps;
}

QString signOf(const QString &symbol)
{
    const QString what = symbol.section(u'_', 0, 0);
    const bool night = symbol.endsWith("_night"_L1);
    if (what.contains("thunder"_L1))
        return u"weather-thunder"_s;
    // The source writes "lightssleetshowers" and "lightssnowshowers", with one s too many.
    if (what.contains("sleet"_L1))
        return u"weather-sleet"_s;
    if (what.contains("snow"_L1))
        return u"weather-snow"_s;
    if (what.contains("rain"_L1))
        return what.startsWith("heavy"_L1) ? u"weather-pour"_s : u"weather-rain"_s;
    if (what == "clearsky"_L1)
        return night ? u"weather-night"_s : u"weather-sun"_s;
    if (what == "fair"_L1 || what == "partlycloudy"_L1)
        return night ? u"weather-night-cloud"_s : u"weather-sun-cloud"_s;
    if (what == "fog"_L1)
        return u"weather-fog"_s;
    return what.isEmpty() ? QString() : u"weather-cloud"_s;
}

QString nameOf(const QString &symbol)
{
    const QString what = symbol.section(u'_', 0, 0);
    const bool light = what.startsWith("light"_L1), heavy = what.startsWith("heavy"_L1), showers = what.contains("showers"_L1);
    if (what.contains("thunder"_L1))
        return what.contains("snow"_L1) ? u"Snow and thunder"_s : u"Rain and thunder"_s;
    if (what.contains("sleet"_L1))
        return light ? u"Light sleet"_s : heavy ? u"Heavy sleet"_s : u"Sleet"_s;
    if (what.contains("snow"_L1))
        return light ? u"Light snow"_s : heavy ? u"Heavy snow"_s : u"Snow"_s;
    if (what.contains("rain"_L1) && showers)
        return light ? u"Light showers"_s : heavy ? u"Heavy showers"_s : u"Showers"_s;
    if (what.contains("rain"_L1))
        return light ? u"Light rain"_s : heavy ? u"Heavy rain"_s : u"Rain"_s;
    if (what == "clearsky"_L1)
        return symbol.endsWith("_day"_L1) ? u"Sunny"_s : u"Clear"_s;
    if (what == "fair"_L1)
        return u"Mostly clear"_s;
    if (what == "partlycloudy"_L1)
        return u"Partly cloudy"_s;
    if (what == "fog"_L1)
        return u"Fog"_s;
    return what == "cloudy"_L1 ? u"Cloudy"_s : QString();
}

Units usualIn(const QString &country)
{
    // Fahrenheit: Unicode's list of who uses it (CLDR, unitPreferenceData, temperature "weather").
    static const QStringList fahrenheit{u"BS"_s, u"BZ"_s, u"KY"_s, u"PR"_s, u"PW"_s, u"US"_s};
    static const QStringList metres{u"CN"_s, u"DK"_s, u"FI"_s, u"JP"_s, u"KR"_s, u"NO"_s, u"RU"_s, u"SE"_s};
    Units units;
    units.fahrenheit = fahrenheit.contains(country);
    if (country == "US"_L1 || country == "GB"_L1 || country == "PR"_L1)
        units.wind = u"mph"_s;
    else if (metres.contains(country))
        units.wind = u"m/s"_s;
    return units;
}

int degrees(double celsius, const Units &units)
{
    return qRound(units.fahrenheit ? celsius * 9 / 5 + 32 : celsius);
}

double windIn(double metresASecond, const Units &units)
{
    return units.wind == "mph"_L1 ? metresASecond * 2.236936 : units.wind == "m/s"_L1 ? metresASecond : metresASecond * 3.6;
}

/// The last step that is not after `when`, or -1. A forecast fetched a little early begins later.
static qsizetype indexAt(const QList<Step> &steps, const QDateTime &when)
{
    if (steps.isEmpty() || when.secsTo(steps.first().at) > 3600)
        return -1;
    const auto after = std::upper_bound(steps.begin(), steps.end(), when, [](const QDateTime &when, const Step &step) { return when < step.at; });
    const qsizetype at = qMax(0, after - steps.begin() - 1);
    return steps[at].at.secsTo(when) >= 6 * 3600 ? -1 : at;
}

std::optional<Now> now(const QList<Step> &steps, const QDateTime &when)
{
    const qsizetype at = indexAt(steps, when);
    if (at < 0)
        return {};
    const Step &step = steps[at];
    Now is{*step.warm, step.symbol1.isEmpty() ? step.symbol6 : step.symbol1, step.wind, step.damp};
    // Between two moments it is something between them.
    if (at + 1 < steps.size() && when > step.at) {
        const double part = double(step.at.secsTo(when)) / step.at.secsTo(steps[at + 1].at);
        is.warm += (*steps[at + 1].warm - *step.warm) * part;
    }
    return is;
}

QList<Hour> hours(const QList<Step> &steps, const QDateTime &when, int most)
{
    QList<Hour> hours;
    for (qsizetype at = indexAt(steps, when); at >= 0 && at < steps.size() && hours.size() < most; ++at) {
        const Step &step = steps[at];
        if (step.symbol1.isEmpty())
            break;
        hours << Hour{step.at, *step.warm, step.symbol1, step.rain1.value_or(0)};
    }
    return hours;
}

QList<Day> days(const QList<Step> &steps, const QDateTime &when, const QTimeZone &zone)
{
    QList<Day> days;
    const QDate today = when.toTimeZone(zone).date();
    QDateTime counted;     // rain is known up to here
    int nearest = 24 * 60; // how far from the middle of the day its drawing is, in minutes
    for (qsizetype at = qMax(0, indexAt(steps, when)); at < steps.size(); ++at) {
        const Step &step = steps[at];
        // The hour we are in can have begun yesterday.
        const QDateTime there = qMax(step.at, qMin(when, step.at.addSecs(3600))).toTimeZone(zone);
        if (there.date() < today)
            continue;
        if (days.isEmpty() || days.last().date != there.date()) {
            days << Day{there.date(), *step.warm, *step.warm, {}, 0};
            nearest = 24 * 60;
        }
        Day &day = days.last();
        const bool hourly = !step.symbol1.isEmpty();
        day.low = std::min(day.low, *step.warm);
        day.high = std::max(day.high, *step.warm);
        // What six hours hold counts only while they are all of this day, or tonight's cold would
        // make yesterday colder.
        if (!hourly && there.addSecs(6 * 3600 - 1).date() == day.date) {
            day.low = std::min(day.low, step.low6.value_or(day.low));
            day.high = std::max(day.high, step.high6.value_or(day.high));
        }
        if (const auto rain = hourly ? step.rain1 : step.rain6; rain && (!counted.isValid() || step.at >= counted)) {
            day.rain += *rain;
            counted = step.at.addSecs(hourly ? 3600 : 6 * 3600);
        }
        // The drawing is that of the six hours around noon, and of today what is left of it.
        const QString symbol = step.symbol6.isEmpty() ? step.symbol1 : step.symbol6;
        const int from = qAbs(there.time().msecsSinceStartOfDay() / 60000 - 10 * 60);
        if (!symbol.isEmpty() && (day.symbol.isEmpty() || from < nearest)) {
            day.symbol = symbol;
            nearest = from;
        }
    }
    // Half of a day would say that it stays as cold as its morning.
    if (days.size() > 1 && steps.last().at.toTimeZone(zone).time().hour() < 15)
        days.removeLast();
    return days;
}

QList<Part> parts(const QList<Step> &steps, const QDateTime &when, const QDate &date, const QTimeZone &zone)
{
    QList<Part> parts;
    QDateTime told; // the forecast is told up to here
    for (qsizetype at = qMax(0, indexAt(steps, when)); at < steps.size(); ++at) {
        const Step &step = steps[at];
        const bool hourly = !step.symbol1.isEmpty();
        const QString symbol = hourly ? step.symbol1 : step.symbol6;
        // The last steps an hour apart can already speak of six hours each, which overlap.
        if (symbol.isEmpty() || (told.isValid() && step.at < told))
            continue;
        const int hours = hourly ? 1 : 6;
        told = step.at.addSecs(hours * 3600);
        // As in days(): the hour we are in can have begun yesterday.
        if (qMax(step.at, qMin(when, step.at.addSecs(3600))).toTimeZone(zone).date() != date)
            continue;
        Part part{step.at, hours, *step.warm, *step.warm, symbol, (hourly ? step.rain1 : step.rain6).value_or(0), step.wind};
        if (!hourly) {
            part.low = std::min(part.low, step.low6.value_or(part.low));
            part.high = std::max(part.high, step.high6.value_or(part.high));
        }
        for (qsizetype next = at + 1; next < steps.size() && steps[next].at <= told; ++next)
            if (steps[next].wind)
                part.wind = std::max(part.wind.value_or(0), *steps[next].wind);
        parts << part;
    }
    return parts;
}

QDateTime until(const QByteArray &expires, const QDateTime &now)
{
    // Qt's own reader of such dates does not know "GMT", which is what HTTP writes.
    QDateTime said = QLocale::c().toDateTime(QString::fromLatin1(expires), u"ddd, dd MMM yyyy HH:mm:ss 'GMT'"_s);
    said.setTimeZone(QTimeZone::UTC);
    return qBound(now.addSecs(600), said.isValid() ? said : now.addSecs(1800), now.addSecs(6 * 3600));
}

int pause(int status, int times)
{
    return status == 429 || status == 403 ? 60 : QList<int>{1, 5, 15, 30}[qBound(0, times, 3)];
}

}
