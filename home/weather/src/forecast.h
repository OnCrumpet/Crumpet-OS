// The weather as MET Norway sends it (https://api.met.no/weatherapi/locationforecast/2.0/documentation),
// made into what a person wants to know. Nothing here asks the network or the clock, so that it can be tested.
#pragma once
#include <QByteArray>
#include <QDateTime>
#include <QTimeZone>
#include <QVariantMap>
#include <optional>

namespace forecast {

/// One moment of the forecast. What the source leaves out stays empty.
struct Step {
    QDateTime at;
    std::optional<double> warm, wind, damp; ///< degrees Celsius, metres a second, percent
    QString symbol1, symbol6;               ///< its name for the next hour, and the next six
    std::optional<double> rain1, rain6;     ///< millimetres
    std::optional<double> low6, high6;
};

/// Empty if this is no forecast.
QList<Step> read(const QByteArray &json);

/// The drawing in ui/signs for one of the source's symbols, "heavyrainshowersandthunder_night".
QString signOf(const QString &symbol);
/// What it is called, in English: a key for words/.
QString nameOf(const QString &symbol);

struct Units {
    bool fahrenheit = false;
    QString wind = QStringLiteral("km/h"); ///< or "mph" or "m/s"
    bool operator==(const Units &) const = default;
};
/// What is usual in a country.
Units usualIn(const QString &country);
int degrees(double celsius, const Units &units);
double windIn(double metresASecond, const Units &units);

struct Hour { QDateTime at; double warm; QString symbol; double rain; };
struct Day { QDate date; double low, high; QString symbol; double rain; };
/// A part of a day: an hour, or six where the source no longer goes by the hour.
struct Part { QDateTime at; int hours; double low, high; QString symbol; double rain; std::optional<double> wind; };
struct Now { double warm; QString symbol; std::optional<double> wind, damp; };

/// Empty when the forecast doesn't reach this moment, because it is too old.
std::optional<Now> now(const QList<Step> &steps, const QDateTime &when);
/// By the hour as far as the source goes by the hour, at most `most`, from the one we are in.
QList<Hour> hours(const QList<Step> &steps, const QDateTime &when, int most);
/// By the days of the place's own clock, from today on. A last day that is only begun is left out.
QList<Day> days(const QList<Step> &steps, const QDateTime &when, const QTimeZone &zone);

/// The parts of one of those days, from `when` on. The wind is the strongest at the beginning and
/// the end of the part: the source says no more.
QList<Part> parts(const QList<Step> &steps, const QDateTime &when, const QDate &date, const QTimeZone &zone);

/// When to ask the service again, by the Expires of its answer: never sooner than after ten
/// minutes, whatever it says, and never later than after six hours.
QDateTime until(const QByteArray &expires, const QDateTime &now);
/// After an answer that was none, how many minutes to wait: longer each time, and an hour if there
/// were too many requests or we are not wanted. `times`: how often it failed before.
int pause(int status, int times);

}
