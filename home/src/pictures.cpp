#include "pictures.h"
#include "behind.h"
#include <QColor>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QIcon>
#include <QImageReader>
#include <QMutex>
#include <QPainter>
#include <QQmlEngine>
#include <QRandomGenerator>
#include <QSvgRenderer>
#include <QStandardPaths>
#include <QUrl>

using namespace Qt::StringLiterals;

static QMutex s_lock;
static QHash<QString, QImage> s_windows;
static QSize s_card(640, 360);
static int s_corner = 28;

static QIcon iconOf(const QString &name)
{
    // A path can come from any app with something to say, and need not be a picture.
    if (name.startsWith(u'/'))
        if (const QFileInfo file(name); file.isFile() && file.size() < 20'000'000)
            return QIcon(name);
    if (const QIcon icon = QIcon::fromTheme(name); !icon.isNull())
        return icon;
    // Qt and KDE look once which folders there are. An app added since may have brought the first
    // icon in a new one, as the first Flatpak does.
    for (const QString &data : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation))
        for (const auto &size : {"scalable/apps/%1.svg"_L1, "512x512/apps/%1.png"_L1, "256x256/apps/%1.png"_L1, "128x128/apps/%1.png"_L1, "64x64/apps/%1.png"_L1, "48x48/apps/%1.png"_L1})
            if (const QString file = data + u"/icons/hicolor/"_s + QString(size).arg(name); !name.contains(u'/') && QFile::exists(file))
                return QIcon(file);
    return {};
}

bool Pictures::hasIcon(const QString &name)
{
    return !iconOf(name).isNull();
}

namespace {

/// image://app/NAME, or image://app/NAME?NUMBER so that one found later has a new address.
class AppIcons : public QQuickImageProvider
{
public:
    AppIcons() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &wanted) override
    {
        const QSize asked = wanted.isValid() && !wanted.isEmpty() ? wanted : QSize(256, 256);
        QIcon icon = iconOf(QUrl::fromPercentEncoding(id.toUtf8()).section(u'?', 0, 0));
        if (icon.isNull())
            icon = QIcon::fromTheme(u"application-x-executable"_s);
        QPixmap picture = icon.pixmap(asked, 1.0);
        // An icon that fills its square gets the round corners other icons already have.
        const QImage seen = picture.toImage();
        if (!seen.isNull() && qAlpha(seen.pixel(1, 1)) > 200 && qAlpha(seen.pixel(seen.width() - 2, seen.height() - 2)) > 200) {
            QPixmap round(picture.size());
            round.fill(Qt::transparent);
            QPainter painter(&round);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QBrush(picture));
            painter.drawRoundedRect(round.rect(), round.width() * 0.22, round.height() * 0.22);
            painter.end();
            picture = round;
        }
        if (size)
            *size = picture.size();
        return picture;
    }
};

/// image://sign/NAME/COLOUR draws ui/signs/NAME.svg, its "currentColor" replaced. COLOUR has no "#".
class Signs : public QQuickImageProvider
{
public:
    explicit Signs(const QString &folder) : QQuickImageProvider(QQuickImageProvider::Image), m_folder(folder) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &wanted) override
    {
        const QString name = id.section(u'/', 0, 0), colour = id.section(u'/', 1, 1);
        QFile file(m_folder + u"/signs/"_s + name + u".svg"_s);
        // The phone has a few of its own, and the rest are the TV's.
        if (!file.exists())
            file.setFileName(m_folder + u"/../ui/signs/"_s + name + u".svg"_s);
        const QSize asked = wanted.isValid() && !wanted.isEmpty() ? wanted : QSize(48, 48);
        QImage picture(asked, QImage::Format_ARGB32_Premultiplied);
        picture.fill(Qt::transparent);
        if (file.open(QIODevice::ReadOnly)) {
            QByteArray text = file.readAll();
            text.replace("currentColor", "#" + colour.toLatin1());
            QSvgRenderer drawing(text);
            QPainter painter(&picture);
            painter.setRenderHint(QPainter::Antialiasing);
            drawing.render(&painter);
        }
        if (size)
            *size = asked;
        return picture;
    }
private:
    QString m_folder;
};

/// image://glow/COLOUR: a soft light from the top right on the page's own dark. Drawn once for
/// each colour and small, with a little noise, as a slow computer cannot blur this on the fly
/// and an even fade shows bands on a large TV.
class Glow : public QQuickImageProvider
{
public:
    Glow() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &) override
    {
        const QColor light(u'#' + id);
        const QColor top(0x15, 0x1a, 0x26), bottom(0x0b, 0x0d, 0x12);
        constexpr int width = 640, height = 360;
        QImage picture(width, height, QImage::Format_RGB32);
        QRandomGenerator noise(7);
        for (int y = 0; y < height; ++y) {
            auto *line = reinterpret_cast<QRgb *>(picture.scanLine(y));
            const double down = double(y) / height;
            for (int x = 0; x < width; ++x) {
                const double across = (double(x) / width - 0.86) / 0.75, over = (down - 0.12) / 0.72;
                const double far = std::min(1.0, std::sqrt(across * across + over * over));
                const double much = 0.62 * (1 - far) * (1 - far) * (1 + 2 * far); // Smooth at both ends.
                const auto mix = [&](int from, int to, int glow) {
                    const double ground = from + (to - from) * down;
                    return int(ground + (glow - ground) * much + noise.generateDouble());
                };
                line[x] = qRgb(mix(top.red(), bottom.red(), light.red()), mix(top.green(), bottom.green(), light.green()), mix(top.blue(), bottom.blue(), light.blue()));
            }
        }
        if (size)
            *size = picture.size();
        return picture;
    }
};

/// image://behind/NUMBER: the picture of one's own, the number only so that a new one has a new name.
class Behind : public QQuickImageProvider
{
public:
    Behind() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &, QSize *size, const QSize &wanted) override
    {
        QImageReader reader(behind::file());
        reader.setDecideFormatFromContent(true);
        reader.setAutoTransform(true);
        const QImage picture = behind::readable(reader.read(), wanted.isEmpty() ? QSize(1920, 1080) : wanted);
        if (size)
            *size = picture.size();
        return picture;
    }
};

/// image://window/WINDOW/NUMBER, the number only so that a new picture has a new name.
class OpenWindows : public QQuickImageProvider
{
public:
    OpenWindows() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &) override
    {
        const QMutexLocker locked(&s_lock);
        const QImage picture = s_windows.value(QUrl::fromPercentEncoding(id.section(u'/', 0, 0).toUtf8()));
        if (size)
            *size = picture.size();
        return picture;
    }
};

}

void Pictures::provideTo(QQmlEngine *engine, const QString &uiFolder)
{
    engine->addImageProvider(u"app"_s, new AppIcons);
    engine->addImageProvider(u"sign"_s, new Signs(uiFolder));
    engine->addImageProvider(u"glow"_s, new Glow);
    engine->addImageProvider(u"behind"_s, new Behind);
    engine->addImageProvider(u"window"_s, new OpenWindows);
}

QString Pictures::colourOf(const QString &icon)
{
    static QHash<QString, QString> known;
    if (const auto before = known.constFind(icon); before != known.constEnd())
        return *before;
    const QIcon found = iconOf(icon);
    const QImage picture = found.pixmap(48, 48).toImage().convertToFormat(QImage::Format_ARGB32);
    // The hue most of the icon has, strong colours counting for more than pale ones.
    double weight[24] = {}, sum[24][3] = {};
    for (int y = 0; y < picture.height(); ++y)
        for (int x = 0; x < picture.width(); ++x) {
            const QColor c = picture.pixelColor(x, y);
            if (c.alpha() < 128 || c.hsvSaturationF() < 0.2 || c.valueF() < 0.15)
                continue;
            const int at = std::min(23, int(c.hsvHueF() * 24));
            const double w = c.hsvSaturationF() * c.valueF();
            weight[at] += w;
            sum[at][0] += w * c.redF(), sum[at][1] += w * c.greenF(), sum[at][2] += w * c.blueF();
        }
    const auto most = std::max_element(std::begin(weight), std::end(weight)) - std::begin(weight);
    QColor colour(0x2b, 0x32, 0x42); // For an icon without a colour.
    if (weight[most] > 20) {
        colour = QColor::fromRgbF(sum[most][0] / weight[most], sum[most][1] / weight[most], sum[most][2] / weight[most]);
        // Dark enough for white words on it, whatever the icon.
        colour = QColor::fromHslF(colour.hslHueF(), std::min(0.55f, colour.hslSaturationF()), 0.3);
    }
    if (!found.isNull())
        known[icon] = colour.name();
    return colour.name();
}

void Pictures::cardSize(const QSize &size, int corner)
{
    const QMutexLocker locked(&s_lock);
    s_card = size;
    s_corner = corner;
}

QImage Pictures::card(const QImage &window)
{
    // This runs beside the screen, and a phone may be turned meanwhile.
    s_lock.lock();
    const QSize size = s_card;
    const int corner = s_corner;
    s_lock.unlock();
    QImage small(size, QImage::Format_ARGB32_Premultiplied);
    small.fill(Qt::transparent);
    const QImage scaled = window.scaled(small.size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QBrush brush(scaled.convertToFormat(QImage::Format_RGB32));
    brush.setTransform(QTransform::fromTranslate((small.width() - scaled.width()) / 2, 0));
    QPainter painter(&small);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(255, 255, 255, 40), 3));
    painter.setBrush(brush);
    painter.drawRoundedRect(QRectF(small.rect()).adjusted(1, 1, -1, -1), corner, corner);
    return small;
}

void Pictures::keep(const QString &window, const QImage &picture)
{
    const QMutexLocker locked(&s_lock);
    s_windows[window] = picture;
}

void Pictures::forget(const QString &window)
{
    const QMutexLocker locked(&s_lock);
    s_windows.remove(window);
}
