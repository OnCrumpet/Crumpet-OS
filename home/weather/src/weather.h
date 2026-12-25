// What the app shows of the weather: the person's places, each with its forecast in words and
// numbers that are ready to be drawn.
#pragma once
#include "choices.h"
#include "source.h"
#include "towns.h"
#include <QObject>
#include <QTimer>
#include <QVariantList>

class Weather : public QObject
{
    Q_OBJECT
    /// { name, about, time, known, looking, failed, fetched, now, hours, days } for each place. Each
    /// day has its parts, by the hour or by six hours.
    Q_PROPERTY(QVariantList places MEMBER m_places NOTIFY changed)
    Q_PROPERTY(bool fahrenheit READ fahrenheit WRITE setFahrenheit NOTIFY changed)
    /// "km/h", "mph" or "m/s"
    Q_PROPERTY(QString wind READ wind WRITE setWind NOTIFY changed)
    Q_PROPERTY(bool onHome READ onHome WRITE setOnHome NOTIFY changed)
public:
    /// `folder` has places/, `country` and `zone` are the device's.
    Weather(const QString &folder, const QString &country, const QString &zone, QObject *parent = nullptr);
    bool fahrenheit() const { return m_choices.units(m_country).fahrenheit; }
    void setFahrenheit(bool on) { m_choices.setFahrenheit(on); }
    QString wind() const { return m_choices.units(m_country).wind; }
    void setWind(const QString &unit) { m_choices.setWind(unit); }
    bool onHome() const { return m_choices.onHome(); }
    void setOnHome(bool on) { m_choices.setOnHome(on); }

    /// Towns to choose from: { name, about, spot }. Looked for on the device.
    Q_INVOKABLE QVariantList find(const QString &typed);
    /// The largest ones of a country, "" for the device's.
    Q_INVOKABLE QVariantList largest(const QString &country);
    /// Those codes that have towns.
    Q_INVOKABLE QStringList countries() { return m_towns.countries(); }
    /// Returns where it is now.
    Q_INVOKABLE int add(const QVariantMap &spot);
    Q_INVOKABLE void remove(int index);
    Q_INVOKABLE void putFirst(int index);
    /// Asks again for what is too old. `now`: also what just failed.
    Q_INVOKABLE void look(bool now = false);
    /// Nobody sees it, so nothing is asked for until somebody does again.
    Q_INVOKABLE void rest(bool on);
Q_SIGNALS:
    void changed();

private:
    void draw();
    QVariantMap drawn(const Spot &spot);
    QVariantList listed(const QList<Towns::Town> &towns);
    static QString landOf(const QString &country);
    const QString m_country, m_zone;
    Choices m_choices;
    Source m_source;
    Towns m_towns;
    QVariantList m_places;
    QTimer m_tick;
};
