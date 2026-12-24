// What the kernel was given is on the disk only some time later. Whoever is told that something
// was kept may pull the plug right after.
#pragma once
#include <QFile>
#include <fcntl.h>
#include <unistd.h>

/// A test can let it fail, or take its time.
inline int (*syncFile)(int) = ::fsync;

/// Waits until a file, or the names in a folder, are really there.
inline bool toDisk(const QString &place)
{
    const int file = ::open(QFile::encodeName(place).constData(), O_RDONLY | O_CLOEXEC);
    if (file < 0)
        return false;
    const bool there = syncFile(file) == 0;
    ::close(file);
    return there;
}
