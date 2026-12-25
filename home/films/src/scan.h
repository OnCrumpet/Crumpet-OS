// Looks through folders for films and what lies beside them, and keeps what was found on a network
// drive, so that the covers are there at once the next time, also while the drive is asleep.
#pragma once
#include "shelf.h"
#include <atomic>
#include <functional>

namespace scan {

struct Found {
    QList<shelf::File> files;
    QStringList folders; // That were looked through
    bool whole = true;   // Nothing failed on the way
    bool young = false;  // Something in it was written to a moment ago, and may not be finished
};
/// SOFAR, below, is called for the first time after this many milliseconds.
inline int soon = 1500;
/// ROOT/... : each folder of TOPS, which begin with "/" or are "". KNOWN: notes that were read before.
/// SOFAR is called now and then with what there is already.
Found look(const QString &root, const QStringList &tops, const QList<shelf::File> &known, const std::atomic_bool &stop, const std::function<void(const Found &)> &sofar = {});

/// As a file, and back. An unreadable one is an empty list.
QByteArray pack(const QString &place, const QList<shelf::File> &files);
QList<shelf::File> unpack(const QString &place, const QByteArray &bytes);

}
