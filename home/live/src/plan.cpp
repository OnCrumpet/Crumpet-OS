#include "plan.h"

using namespace Qt::StringLiterals;

namespace {
constexpr qint64 mega = 1'000'000;
/// COUNT channels side by side, WIDTH MHz each.
void row(QList<Place> &all, const QString &system, double first, int width, int count)
{
    for (int i = 0; i < count; ++i)
        all << Place{system, qint64(first * mega) + i * width * mega, int(width * mega)};
}
}

QList<Place> plan::places(QLocale::Territory country, const QStringList &systems, bool everywhere)
{
    using enum QLocale::Territory;
    QList<Place> all;
    // North America's channels 2 to 36. 37 is for radio telescopes, and what was above it went to phones:
    // https://www.fcc.gov/node/203800. South Korea still uses higher ones, up to 51.
    if (systems.contains("ATSC"_L1)) {
        row(all, u"ATSC"_s, 57, 6, 3);
        row(all, u"ATSC"_s, 79, 6, 2);
        row(all, u"ATSC"_s, 177, 6, 7);
        row(all, u"ATSC"_s, 473, 6, everywhere || country == SouthKorea ? 38 : 23);
    }
    // The rest of the world that uses DVB: https://git.linuxtv.org/dtv-scan-tables.git, "auto-Default",
    // "auto-Australia" and "auto-Taiwan". Phones have what is above 694 MHz in most of it by now, and
    // looking there takes a minute, so only "everywhere" does.
    for (const QString &system : {u"DVBT"_s, u"DVBT2"_s}) {
        if (!systems.contains(system))
            continue;
        if (country == Australia) {
            row(all, system, 177.5, 7, 8);
            row(all, system, 529.5, 7, 24);
        } else if (country == Taiwan || country == Colombia || country == Panama) {
            row(all, system, 473, 6, 38);
        } else if (!everywhere) {
            row(all, system, 177.5, 7, 8);
            row(all, system, 474, 8, 28);
        }
        if (everywhere) {
            row(all, system, 177.5, 7, 8);
            row(all, system, 474, 8, 48);
            if (country != Taiwan && country != Colombia && country != Panama)
                row(all, system, 473, 6, 38);
            if (country != Australia)
                row(all, system, 529.5, 7, 24);
        }
    }
    // One after the other, and both kinds of one frequency together: whoever watches sees it go up.
    std::stable_sort(all.begin(), all.end(), [](const Place &a, const Place &b) { return a.frequency < b.frequency; });
    all.erase(std::unique(all.begin(), all.end()), all.end());
    return all;
}
