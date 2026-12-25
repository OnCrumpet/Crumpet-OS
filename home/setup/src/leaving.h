// The setup's last page as a file, from the setup to `keep` and `cover`: how wide and how high it is,
// then its dots as they are. `keep` runs as administrator and any program of the person could have
// written the file, so there is nothing in it to decode, and what does not add up is no picture.
#pragma once
#include <QFile>
#include <QImage>
#include <array>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace leaving
{
using Size = std::array<qint32, 2>;
constexpr int longest = 8192;

inline bool save(const QImage &picture, const QString &path)
{
    const QImage plain = picture.convertToFormat(QImage::Format_RGB32);
    QFile file(path);
    if (plain.isNull() || !file.open(QIODevice::WriteOnly))
        return false;
    const Size size{plain.width(), plain.height()};
    file.write(reinterpret_cast<const char *>(size.data()), sizeof size);
    for (int y = 0; y < plain.height(); ++y)
        file.write(reinterpret_cast<const char *>(plain.constScanLine(y)), plain.width() * 4);
    return file.flush() && file.error() == QFile::NoError;
}

inline QImage load(const QString &path)
{
    // Not through a link, and without waiting for one who never writes.
    const int from = open(QFile::encodeName(path).constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    QFile file;
    struct stat about{};
    if (from < 0 || !file.open(from, QIODevice::ReadOnly, QFile::AutoCloseHandle) || fstat(from, &about) || !S_ISREG(about.st_mode))
        return {};
    Size size{};
    if (file.read(reinterpret_cast<char *>(size.data()), sizeof size) != sizeof size)
        return {};
    const auto [width, height] = size;
    if (width < 1 || height < 1 || width > longest || height > longest || about.st_size != qint64(sizeof size) + qint64(width) * height * 4)
        return {};
    QImage picture(width, height, QImage::Format_RGB32);
    for (int y = 0; y < height && !picture.isNull(); ++y)
        if (file.read(reinterpret_cast<char *>(picture.scanLine(y)), width * 4) != width * 4)
            return {};
    return picture;
}
}
