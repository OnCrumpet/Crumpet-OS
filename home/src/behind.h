// A picture of one's own behind the home screen. Crumpet Photos puts it there, and it is a plain file: another one in its place does as well.
#pragma once
#include <QImage>
#include <QPainter>
#include <QStandardPaths>
#include <algorithm>
#include <array>
#include <cmath>

namespace behind {

inline QString folder() { return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/crumpet-home"); }
inline QString file() { return folder() + QStringLiteral("/behind.jpg"); }

/// How bright it looks, green most of all, from 0 to 255.
inline int light(QRgb c) { return int(std::sqrt(0.2126 * qRed(c) * qRed(c) + 0.7152 * qGreen(c) * qGreen(c) + 0.0722 * qBlue(c) * qBlue(c))); }

/// Fills the screen, and is dark enough for the words on it, whatever it shows: a bright one is darkened more, and what shines in a
/// dark one is held back. Even a white picture leaves the grey words readable.
inline QImage readable(const QImage &picture, const QSize &screen)
{
    if (picture.isNull() || screen.isEmpty())
        return {};
    QImage whole(screen, QImage::Format_RGB32);
    whole.fill(QColor(0x0b, 0x0d, 0x12)); // seen where the picture lets something through
    const QImage scaled = picture.scaled(screen, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QPainter(&whole).drawImage((screen.width() - scaled.width()) / 2, (screen.height() - scaled.height()) / 2, scaled);
    // How bright most of it is: only a tenth is brighter than this.
    std::array<int, 256> many{};
    int all = 0;
    for (int y = 0; y < whole.height(); y += 4)
        for (int x = 0; x < whole.width(); x += 4, ++all)
            ++many[light(whole.pixel(x, y))];
    int bright = 255;
    for (int brighter = many[255]; bright > 1 && brighter < all / 10;)
        brighter += many[--bright];
    const double much = std::min(0.6, 54.0 / bright);
    // The three parts of a colour by the same amount, or a blue sky would turn grey.
    std::array<double, 256> times{};
    for (int i = 1; i < 256; ++i) {
        const double dark = i * much;
        times[i] = (dark <= 50 ? dark : 50 + (dark - 50) * 0.1) / i;
    }
    times[0] = much;
    for (int y = 0; y < whole.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(whole.scanLine(y));
        for (int x = 0; x < whole.width(); ++x) {
            const double by = times[light(line[x])];
            line[x] = qRgb(int(qRed(line[x]) * by), int(qGreen(line[x]) * by), int(qBlue(line[x]) * by));
        }
    }
    return whole;
}

}
