#include "choices.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

Choices::Choices(QObject *parent)
    : QObject(parent)
    , m_settings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-weather.conf"_s, QSettings::IniFormat)
{
}

void Choices::set(const char *what, const QVariant &value)
{
    m_settings.setValue(what, value);
    m_settings.sync();
    Q_EMIT changed();
}

QList<Spot> Choices::spots() const
{
    QList<Spot> spots;
    const auto all = QJsonDocument::fromJson(m_settings.value("places").toByteArray()).array();
    for (const auto &one : all) {
        const Spot spot{one["name"_L1].toString(), one["region"_L1].toString(), one["country"_L1].toString(), one["zone"_L1].toString(),
                        one["lat"_L1].toDouble(), one["lon"_L1].toDouble()};
        if (!spot.name.isEmpty() && qAbs(spot.lat) <= 90 && qAbs(spot.lon) <= 180)
            spots << spot;
    }
    return spots;
}

void Choices::setSpots(const QList<Spot> &spots)
{
    QJsonArray all;
    for (const Spot &spot : spots)
        all << QJsonObject{{u"name"_s, spot.name}, {u"region"_s, spot.region}, {u"country"_s, spot.country}, {u"zone"_s, spot.zone}, {u"lat"_s, spot.lat}, {u"lon"_s, spot.lon}};
    set("places", QJsonDocument(all).toJson(QJsonDocument::Compact));
}

forecast::Units Choices::units(const QString &country) const
{
    forecast::Units units = forecast::usualIn(country);
    units.fahrenheit = m_settings.value("fahrenheit", units.fahrenheit).toBool();
    const QString wind = m_settings.value("wind", units.wind).toString();
    if (wind == "km/h"_L1 || wind == "mph"_L1 || wind == "m/s"_L1)
        units.wind = wind;
    return units;
}
