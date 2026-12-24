#include "pictures.h"
#include <QColorSpace>
#include <QFile>
#include <QImageReader>

/// What Qt opens by itself, told from the first bytes: a name is often wrong.
static QByteArray plainFormat(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray start = file.read(16);
    return start.startsWith("\xff\xd8\xff") ? "jpeg" : start.startsWith("\x89PNG") ? "png" : start.startsWith("GIF8") ? "gif"
        : start.startsWith("RIFF") && start.sliced(8).startsWith("WEBP") ? "webp" : "";
}

QImage photo::open(const QString &path, QSize bound, bool cover, bool every)
{
    QImageReader reader(path);
    if (const QByteArray format = plainFormat(path); !format.isEmpty()) {
        reader.setAutoDetectImageFormat(false);
        reader.setFormat(format);
    } else if (every) {
        reader.setDecideFormatFromContent(true);
    } else {
        return {};
    }
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    if (size.isValid() && bound.isValid()) {
        const bool lies = reader.transformation() & QImageIOHandler::TransformationRotate90;
        const QSize fit = size.scaled(lies ? bound.transposed() : bound, cover ? Qt::KeepAspectRatioByExpanding : Qt::KeepAspectRatio);
        if (fit.width() < size.width())
            reader.setScaledSize(fit.expandedTo({1, 1}));
    }
    QImage image = reader.read();
    if (image.isNull())
        return {};
    // Phones store more colours than most screens show, and without this those look pale.
    if (const QColorSpace own = image.colorSpace(); own.isValid() && own != QColorSpace(QColorSpace::SRgb))
        image.convertToColorSpace(QColorSpace::SRgb);
    return image.convertToFormat(image.hasAlphaChannel() ? QImage::Format_ARGB32_Premultiplied : QImage::Format_RGB32);
}
