// Where channels can be in the air: which frequencies a country uses for television from an aerial.
#pragma once
#include <QList>
#include <QLocale>
#include <QStringList>

struct Place {
    QString system;      // "ATSC", "DVBT" or "DVBT2"
    qint64 frequency = 0; // the middle of it, in Hz
    int width = 0;       // in Hz
    bool operator==(const Place &) const = default;
};

namespace plan {
/// What to try in this country with a tuner that knows SYSTEMS. EVERYWHERE: what other countries use too.
QList<Place> places(QLocale::Territory country, const QStringList &systems, bool everywhere = false);
}
