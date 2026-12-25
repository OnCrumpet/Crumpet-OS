#include "../src/bells.h"
#include "../src/forecast.h"
#include "../src/towns.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTest>

using namespace Qt::StringLiterals;

class SkyTest : public QObject
{
    Q_OBJECT
    static QDateTime utc(const char *when) { return QDateTime::fromString(QString::fromLatin1(when), Qt::ISODate); }
    /// By the hour for two days, then by six hours, as the source sends it. It gets a degree
    /// warmer each hour until 12 and colder after it, and 0.5 mm fall each hour.
    static QByteArray sample(int hourly = 48)
    {
        QJsonArray series;
        const QDateTime start = utc("2026-12-24T00:00:00Z");
        for (int hour = 0; hour <= 9 * 24; hour += hour < 48 ? 1 : 6) {
            const int of = hour % 24;
            const double warm = of <= 12 ? of : 24 - of;
            QJsonObject data{{"instant", QJsonObject{{"details", QJsonObject{{"air_temperature", warm}, {"wind_speed", 5.0}, {"relative_humidity", 80.4}}}}}};
            if (hour < hourly)
                data["next_1_hours"] = QJsonObject{{"summary", QJsonObject{{"symbol_code", of < 8 ? "clearsky_night" : "rain"}}}, {"details", QJsonObject{{"precipitation_amount", 0.5}}}};
            if (hour < 9 * 24)
                data["next_6_hours"] = QJsonObject{{"summary", QJsonObject{{"symbol_code", of >= 9 && of < 15 ? "cloudy" : "fog"}}},
                    {"details", QJsonObject{{"precipitation_amount", 3.0}, {"air_temperature_min", warm - 2}, {"air_temperature_max", warm + 2}}}};
            series << QJsonObject{{"time", start.addSecs(hour * 3600).toString(Qt::ISODate)}, {"data", data}};
        }
        return QJsonDocument(QJsonObject{{"properties", QJsonObject{{"timeseries", series}}}}).toJson();
    }

private Q_SLOTS:
    void whatIsNoForecastIsEmpty()
    {
        QVERIFY(forecast::read("").isEmpty());
        QVERIFY(forecast::read("<html>").isEmpty());
        QVERIFY(forecast::read("{\"properties\":{\"timeseries\":[{\"time\":\"x\"},{}]}}").isEmpty());
        QVERIFY(!forecast::now({}, utc("2026-12-24T00:00:00Z")));
        QVERIFY(forecast::hours({}, utc("2026-12-24T00:00:00Z"), 5).isEmpty());
        QVERIFY(forecast::days({}, utc("2026-12-24T00:00:00Z"), QTimeZone::UTC).isEmpty());
    }
    void nowIsBetweenTwoHours()
    {
        const auto steps = forecast::read(sample());
        const auto now = forecast::now(steps, utc("2026-12-24T10:30:00Z"));
        QCOMPARE(now->warm, 10.5);
        QCOMPARE(now->symbol, "rain");
        // Fetched a moment before the hour it begins with, and long ago.
        QVERIFY(forecast::now(steps, utc("2026-12-23T23:30:00Z")));
        QVERIFY(!forecast::now(steps, utc("2026-12-23T20:00:00Z")));
        QVERIFY(!forecast::now(steps, utc("2027-01-03T00:00:00Z")));
    }
    void hoursEndWhereTheSourceStopsCountingThem()
    {
        const auto steps = forecast::read(sample());
        QCOMPARE(forecast::hours(steps, utc("2026-12-24T10:30:00Z"), 24).size(), 24);
        QCOMPARE(forecast::hours(steps, utc("2026-12-24T10:30:00Z"), 24).first().at, utc("2026-12-24T10:00:00Z"));
        QCOMPARE(forecast::hours(steps, utc("2026-12-25T20:30:00Z"), 24).size(), 4);
        QVERIFY(forecast::hours(steps, utc("2026-12-28T10:30:00Z"), 24).isEmpty());
    }
    void daysAreThoseOfThePlace()
    {
        const auto steps = forecast::read(sample());
        const auto days = forecast::days(steps, utc("2026-12-24T03:20:00Z"), QTimeZone::UTC);
        QCOMPARE(days.first().date, QDate(2026, 12, 24));
        QCOMPARE(days.first().high, 12.0);
        QCOMPARE(days.first().low, 1.0);
        QCOMPARE(days.first().rain, 21 * 0.5); // what is left of today
        QCOMPARE(days[1].rain, 24 * 0.5);
        QCOMPARE(days[2].rain, 4 * 3.0);       // and no hour is counted twice
        QCOMPARE(days[2].high, 14.0);          // the six hours from 12 say more than their first moment
        QCOMPARE(days[2].symbol, "cloudy");    // that of the day, not of the night
        // The last steps an hour apart can already speak of six hours each, which overlap.
        QCOMPARE(forecast::days(forecast::read(sample(45)), utc("2026-12-24T03:20:00Z"), QTimeZone::UTC)[1].rain, 21 * 0.5 + 3);
        QCOMPARE(days.size(), 9);              // the last moment is midnight of a tenth, which is left out
        // In Tokyo it is already the 24th at noon, and in Los Angeles still the 23rd.
        QCOMPARE(forecast::days(steps, utc("2026-12-24T03:20:00Z"), QTimeZone("Asia/Tokyo")).first().date, QDate(2026, 12, 24));
        const auto west = forecast::days(steps, utc("2026-12-24T03:20:00Z"), QTimeZone("America/Los_Angeles"));
        QCOMPARE(west.first().date, QDate(2026, 12, 23));
        QCOMPARE(west.first().high, 7.0);
        QCOMPARE(west[1].date, QDate(2026, 12, 24));
    }
    void aDayHasItsHoursAndThenItsQuarters()
    {
        auto steps = forecast::read(sample());
        const auto when = utc("2026-12-24T10:30:00Z");
        const auto of = [&](int day) { return forecast::parts(steps, when, QDate(2026, 12, day), QTimeZone::UTC); };
        QCOMPARE(of(24).size(), 14); // what is left of today, with the hour we are in
        QCOMPARE(of(24).first().at, utc("2026-12-24T10:00:00Z"));
        QCOMPARE(of(25).size(), 24);
        QCOMPARE(of(25)[9].hours, 1);
        QCOMPARE(of(25)[9].high, 9.0);
        QCOMPARE(of(25)[9].rain, 0.5);
        const auto quarters = of(26);
        QCOMPARE(quarters.size(), 4);
        QCOMPARE(quarters[2].at, utc("2026-12-26T12:00:00Z"));
        QCOMPARE(quarters[2].hours, 6);
        QCOMPARE(quarters[2].low, 10.0);
        QCOMPARE(quarters[2].high, 14.0);
        QCOMPARE(quarters[2].rain, 3.0);
        // A gale that begins at noon is in the six hours before it too, as it comes at their end.
        for (auto &step : steps)
            if (step.at == utc("2026-12-26T12:00:00Z"))
                step.wind = 20;
        QCOMPARE(of(26)[0].wind, 5.0);
        QCOMPARE(of(26)[1].wind, 20.0);
        QCOMPARE(of(26)[2].wind, 20.0);
        // They add up to the day, and none begins before the last is over, also where the last hours
        // already speak of six.
        for (const int hourly : {48, 45}) {
            steps = forecast::read(sample(hourly));
            for (const auto &zone : {QTimeZone(QTimeZone::UTC), QTimeZone("Asia/Tokyo"), QTimeZone("America/Los_Angeles")})
                for (const auto &day : forecast::days(steps, when, zone)) {
                    double rain = 0;
                    QDateTime last;
                    for (const auto &part : forecast::parts(steps, when, day.date, zone)) {
                        rain += part.rain;
                        QVERIFY(!last.isValid() || (hourly == 48 ? part.at == last : part.at >= last));
                        last = part.at.addSecs(part.hours * 3600);
                    }
                    QCOMPARE(rain, day.rain);
                }
        }
    }
    void everySymbolHasADrawingAndAName()
    {
        QStringList all{"clearsky_day", "clearsky_night", "clearsky_polartwilight", "fair_day", "fair_night", "partlycloudy_day", "partlycloudy_night", "cloudy", "fog"};
        for (const char *what : {"rain", "sleet", "snow"})
            for (const char *much : {"light", "", "heavy"})
                for (const char *how : {"", "showers"})
                    for (const char *thunder : {"", "andthunder"})
                        all << QString::fromLatin1(much) + what + how + thunder + (*how ? "_day" : "");
        all << "lightssleetshowersandthunder_day" << "lightssnowshowersandthunder_night"; // spelt so by the source
        const QDir signs(QStringLiteral(WEATHER_DIR "/../ui/signs"));
        QFile file(QStringLiteral(WEATHER_DIR "/words/de.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto words = QJsonDocument::fromJson(file.readAll()).object();
        for (const QString &symbol : std::as_const(all)) {
            QVERIFY2(signs.exists(forecast::signOf(symbol) + ".svg"), qPrintable(symbol));
            QVERIFY2(words.contains(forecast::nameOf(symbol)), qPrintable(symbol + ": " + forecast::nameOf(symbol)));
        }
        QCOMPARE(forecast::signOf("heavyrainshowersandthunder_night"), "weather-thunder");
        QCOMPARE(forecast::nameOf("lightssnowshowersandthunder_night"), "Snow and thunder");
        QCOMPARE(forecast::signOf(""), "");
        QCOMPARE(forecast::nameOf("something new"), "");
    }
    void unitsAreThoseOfTheCountry()
    {
        QCOMPARE(forecast::degrees(-40, forecast::usualIn("US")), -40);
        QCOMPARE(forecast::degrees(20, forecast::usualIn("US")), 68);
        QCOMPARE(forecast::degrees(-0.4, forecast::usualIn("CA")), 0);
        QCOMPARE(forecast::usualIn("CA").wind, "km/h");
        QCOMPARE(forecast::usualIn("GB").wind, "mph");
        QVERIFY(!forecast::usualIn("GB").fahrenheit);
        QCOMPARE(qRound(forecast::windIn(10, forecast::usualIn("CA"))), 36);
        QCOMPARE(qRound(forecast::windIn(10, forecast::usualIn("US"))), 22);
    }

    void anAlarmRingsNextOnItsDays()
    {
        const QTimeZone toronto("America/Toronto");
        const auto at = [&](int day, int hour, int minute = 0) { return QDateTime(QDate(2026, 12, day), QTime(hour, minute), toronto); };
        bells::Alarm alarm{1, 7 * 60, {}, true, {}};
        QCOMPARE(bells::nextOf(alarm, at(24, 6)), at(24, 7));
        QCOMPARE(bells::nextOf(alarm, at(24, 7)), at(25, 7)); // not twice in the minute it rang
        alarm.days = {1, 2, 3, 4, 5};
        QCOMPARE(bells::nextOf(alarm, at(25, 8)), at(28, 7)); // Friday, so Monday
        alarm.days = {4};
        QCOMPARE(bells::nextOf(alarm, at(24, 7)), at(31, 7));
    }
    void anAlarmInTheHourThatIsLeftOutStillRings()
    {
        const QTimeZone toronto("America/Toronto");
        const bells::Alarm alarm{1, 2 * 60 + 30, {}, true, {}};
        // On 14 March 2027 the clocks go from 2:00 to 3:00.
        QCOMPARE(bells::nextOf(alarm, QDateTime(QDate(2027, 3, 14), QTime(1, 0), toronto)).time(), QTime(3, 30));
        // On 7 November 2027 2:30 comes once, but 1:30 twice: it rings at the first.
        const bells::Alarm twice{1, 90, {}, true, {}};
        const auto next = bells::nextOf(twice, QDateTime(QDate(2027, 11, 7), QTime(0, 0), toronto));
        QCOMPARE(next.toUTC(), utc("2027-11-07T05:30:00Z"));
        QCOMPARE(bells::nextOf(twice, next).date(), QDate(2027, 11, 8));
    }
    void aTimerDoesNotCareWhoSetsTheClock()
    {
        const QDateTime wall = utc("2026-12-24T12:00:00Z");
        const bells::Timer timer{1, 60, wall.addSecs(60), 61000, "a"};
        QCOMPARE(bells::leftOf(timer, {wall.addSecs(3600), 11000, "a"}), 50000);
        // After a restart the other clock began again.
        QCOMPARE(bells::leftOf(timer, {wall.addSecs(45), 3000, "b"}), 15000);
        QCOMPARE(bells::leftOf(timer, {wall.addSecs(75), 3000, "b"}), -15000);
    }
    void theServiceIsNotAskedTooOften()
    {
        const auto now = utc("2026-12-24T12:00:00Z");
        QCOMPARE(forecast::until("Thu, 24 Dec 2026 14:30:00 GMT", now), utc("2026-12-24T14:30:00Z"));
        QCOMPARE(forecast::until("Thu, 24 Dec 2026 11:00:00 GMT", now), utc("2026-12-24T12:10:00Z"));
        QCOMPARE(forecast::until("Fri, 25 Dec 2026 12:00:00 GMT", now), utc("2026-12-24T18:00:00Z"));
        QCOMPARE(forecast::until("soon", now), utc("2026-12-24T12:30:00Z"));
        QCOMPARE(forecast::pause(429, 0), 60);
        QCOMPARE(forecast::pause(403, 0), 60);
        QCOMPARE(forecast::pause(500, 0), 1);
        QCOMPARE(forecast::pause(0, 9), 30);
    }

    void eachIsDueInItsTime()
    {
        const QTimeZone toronto("America/Toronto");
        const auto at = [&](int day, int hour, int minute = 0, int second = 0) { return QDateTime(QDate(2026, 12, day), QTime(hour, minute, second), toronto); };
        const auto moment = [](const QDateTime &wall) { return bells::Moment{wall, 0, "a"}; };
        QList<bells::Timer> timers;
        // Set in the evening. It is looked at many times until it rings.
        QList<bells::Alarm> alarms{{1, 7 * 60, {}, true, {}}, {2, 8 * 60, {5}, true, {}}};
        auto due = bells::due(alarms, timers, moment(at(24, 22)), false);
        QVERIFY(due.news && due.alarms.isEmpty());
        QCOMPARE(alarms[0].next, at(25, 7));
        due = bells::due(alarms, timers, moment(at(25, 6, 59, 50)), false);
        QVERIFY(!due.news && due.alarms.isEmpty());
        QCOMPARE(due.wait, 10000); // and not 20 seconds
        due = bells::due(alarms, timers, moment(at(25, 7)), false);
        QCOMPARE(due.alarms.size(), 1);
        QVERIFY(!alarms[0].on);
        // On Fridays: it stays on, for the next one.
        due = bells::due(alarms, timers, moment(at(25, 8)), false);
        QCOMPARE(due.alarms.size(), 1);
        QVERIFY(alarms[1].on);
        QCOMPARE(alarms[1].next, QDateTime(QDate(2027, 1, 1), QTime(8, 0), toronto));
        // The device was off for long.
        due = bells::due(alarms, timers, moment(QDateTime(QDate(2027, 1, 1), QTime(9, 0), toronto)), false);
        QCOMPARE(due.missedAlarms.size(), 1);
        QVERIFY(due.alarms.isEmpty());
    }

    void anAlarmFollowsAClockThatIsSet()
    {
        const QTimeZone toronto("America/Toronto");
        const auto at = [&](int day, int hour, int minute = 0) { return bells::Moment{QDateTime(QDate(2026, 12, day), QTime(hour, minute), toronto), 0, "a"}; };
        QList<bells::Timer> timers;
        QList<bells::Alarm> alarms{{1, 14 * 60, {}, true, {}}};
        // Without a battery the clock is three days behind, until the network is there.
        bells::due(alarms, timers, at(21, 12), false);
        auto due = bells::due(alarms, timers, at(24, 12, 1), true);
        QVERIFY(due.missedAlarms.isEmpty() && due.alarms.isEmpty() && due.news);
        QCOMPARE(alarms[0].next, at(24, 14).wall);
        // Back by a day.
        bells::due(alarms, timers, at(23, 12), true);
        QCOMPARE(alarms[0].next, at(23, 14).wall);
        // Put right by five minutes, over its hour: it still rings.
        due = bells::due(alarms, timers, at(23, 14, 4), true);
        QCOMPARE(due.alarms.size(), 1);
    }

    void whatIsKeptComesBack()
    {
        const bells::Alarm alarm{4, 400, {1, 7}, false, utc("2026-12-24T12:00:00Z")};
        bells::Alarm again;
        QVERIFY(bells::fromJson(bells::toJson(alarm), again));
        QCOMPARE(bells::toJson(again), bells::toJson(alarm));
        QVERIFY(!bells::fromJson({}, again));
        QVERIFY(!bells::fromJson({{"minutes", 1440}}, again));
        QVERIFY(bells::fromJson({{"minutes", 5}, {"days", QJsonArray{9, 3, 3, 0}}}, again));
        QCOMPARE(again.days, QList<int>{3});
        bells::Timer timer;
        QVERIFY(!bells::fromJson({{"seconds", 5}}, timer));
    }

    void townsAreFoundHoweverTheyAreTyped()
    {
        Towns towns(QStringLiteral(WEATHER_DIR "/places"), "de");
        const auto first = [&](const char *typed) { const auto all = towns.find(QString::fromUtf8(typed), 40); return all.isEmpty() ? QString() : all.first().name + ' ' + all.first().country; };
        QCOMPARE(first("münchen"), "München DE");
        QCOMPARE(first("Munchen"), "München DE");
        QCOMPARE(first("munich"), "München DE");
        QCOMPARE(first("wien"), "Wien AT");
        QCOMPARE(first("saint john's"), first("Saint-John’s"));
        QCOMPARE(Towns::plain(QString::fromUtf8("Ærø-Łódź")), "aero lodz");
        QCOMPARE(first("toronto"), "Toronto CA");
        QCOMPARE(first("malmo"), "Malmö SE");
        QCOMPARE(first("łódź"), first("lodz"));
        QCOMPARE(first("東京"), "Tokio JP");
        QCOMPARE(first("paris, texas"), "Paris US");
        QCOMPARE(first("york"), "York GB"); // before New York
        QVERIFY(towns.find("   ", 5).isEmpty());
        QVERIFY(towns.find("qqqqqq", 5).isEmpty());
        QVERIFY(towns.find("a", 40).size() == 40);
    }
    void townsHaveNamesOfTheLanguage()
    {
        Towns towns(QStringLiteral(WEATHER_DIR "/places"), "ja");
        const auto tokyo = towns.find("tokyo", 1).first();
        QCOMPARE(tokyo.name, QString::fromUtf8("東京都"));
        QCOMPARE(tokyo.zone, "Asia/Tokyo");
        const auto large = towns.largest("CA", "America/Vancouver", 10);
        QCOMPARE(large.size(), 10);
        for (const auto &town : large)
            QCOMPARE(town.zone, "America/Vancouver");
        QVERIFY(towns.countries().size() > 200);
    }
    void everyTownHasWhatTheWeatherNeeds()
    {
        QFile file(QStringLiteral(WEATHER_DIR "/places/towns.tsv"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        int count = 0;
        QSet<QByteArray> zones;
        for (const QByteArray &line : file.readAll().split('\n')) {
            if (line.isEmpty())
                continue;
            const auto part = line.split('\t');
            QVERIFY2(part.size() == 7 && !part[0].isEmpty() && part[2].size() == 2, line.constData());
            QVERIFY2(qAbs(part[4].toDouble()) <= 90 && qAbs(part[5].toDouble()) <= 180, line.constData());
            QVERIFY2(part[4].size() - part[4].indexOf('.') <= 3 && part[5].size() - part[5].indexOf('.') <= 3, line.constData()); // no more is sent
            zones << part[6];
            ++count;
        }
        QVERIFY(count > 50000);
        for (const QByteArray &zone : std::as_const(zones))
            QVERIFY2(QTimeZone(zone).isValid(), zone.constData());
    }

    // A text without a translation shows up in English in the middle of another language.
    void everyLanguageHasEveryText()
    {
        const auto textOf = [](const QString &path) {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        };
        const QDir here(QStringLiteral(WEATHER_DIR));
        QSet<QString> texts{"km/h", "mph", "m/s"};
        for (const char *folder : {"ui", "src"})
            for (const QString &name : QDir(here.filePath(folder)).entryList({"*.qml", "*.cpp", "*.h"})) {
                static const QRegularExpression text("(?:\\btr|qsTr)\\(\"((?:[^\"\\\\]|\\\\.)*)\"\\)");
                for (auto found = text.globalMatch(QString::fromUtf8(textOf(here.filePath(folder) + '/' + name))); found.hasNext();)
                    texts << found.next().captured(1);
            }
        // What the sky is called.
        static const QRegularExpression name("u\"([A-Z][a-z ]+)\"_s");
        for (auto found = name.globalMatch(QString::fromUtf8(textOf(here.filePath("src/forecast.cpp")))); found.hasNext();)
            texts << found.next().captured(1);
        QVERIFY(texts.size() > 60);
        const auto files = QDir(here.filePath("words")).entryList({"*.json"});
        QCOMPARE(files.size(), 11); // English needs none.
        const QByteArray tile = textOf(here.filePath("session/io.github.oncrumpet.weather.desktop"));
        for (const QString &file : files) {
            const auto words = QJsonDocument::fromJson(textOf(here.filePath("words/" + file))).object();
            for (const QString &text : std::as_const(texts)) {
                const QString said = words[text].toString();
                QVERIFY2(!said.isEmpty(), qPrintable(file + " lacks: " + text));
                for (const char *part : {"%1", "%2"})
                    QVERIFY2(text.contains(part) == said.contains(part), qPrintable(file + ": " + said));
            }
            for (const QString &text : words.keys())
                QVERIFY2(texts.contains(text), qPrintable(file + " still has: " + text));
            for (const char *line : {"Name[", "Comment["})
                QVERIFY2(tile.contains(line + file.section('.', 0, 0).toLatin1() + "]="), qPrintable(file));
        }
    }
};
QTEST_APPLESS_MAIN(SkyTest)
#include "sky.moc"
