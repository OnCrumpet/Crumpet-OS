// What the person chose: their places, the units, and whether the home screen shows the weather.
// The app changes it, and the program that keeps the alarms reads it.
#pragma once
#include "forecast.h"
#include <QObject>
#include <QSettings>

struct Spot {
    QString name, region, country, zone;
    double lat = 0, lon = 0;
};

class Choices : public QObject
{
    Q_OBJECT
public:
    explicit Choices(QObject *parent = nullptr);
    /// Another program may have changed it.
    void readAgain() { m_settings.sync(); }
    QList<Spot> spots() const;
    void setSpots(const QList<Spot> &spots);
    /// As they are usual in `country`, unless something else was chosen.
    forecast::Units units(const QString &country) const;
    void setFahrenheit(bool on) { set("fahrenheit", on); }
    void setWind(const QString &unit) { set("wind", unit); }
    /// Off until the person turns it on: it asks for the weather without the app being opened.
    bool onHome() const { return m_settings.value("home", false).toBool(); }
    void setOnHome(bool on) { set("home", on); }
Q_SIGNALS:
    void changed();

private:
    void set(const char *what, const QVariant &value);
    QSettings m_settings;
};
