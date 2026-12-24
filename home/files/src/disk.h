// Copying, moving, deleting and taking all of that back, on this device's own disk. Without a
// screen: the tests use it alone. Three things hold at any moment, also when the power goes:
//   - Nothing half copied has the name of a file. It is made in a folder of its own and then moved.
//   - No file takes the place of another. If the name is taken, the new one gets a number.
//   - What is deleted goes to the bin first (https://specifications.freedesktop.org/trash/latest).
#pragma once
#include <QDateTime>
#include <QList>
#include <QString>
#include <atomic>

namespace disk {

enum class Why { Fine, Stopped, Full, NotAllowed, Gone, IntoItself, BadName, Taken, Other };

struct Result {
    Why why = Why::Fine;
    QString path;   // Where it is now, or what went wrong with which file.
    QString detail; // In the system's words, for Why::Other.
    explicit operator bool() const { return why == Why::Fine; }
};

struct Entry {
    QString path, name;
    bool folder = false;
    qint64 size = 0;
    QDateTime changed;
    QDateTime arrived; // When it came onto this device.
};

struct Binned {
    QString path; // Where it is in the bin.
    QString from; // Where it was.
    QDateTime when;
    bool folder = false;
    qint64 size = 0;
};

/// How far a copy is, told to and stopped from another thread.
struct Meter {
    std::atomic<qint64> bytes = 0;
    std::atomic_bool stop = false;
};

QList<Entry> list(const QString &folder, bool hidden, Result *result = nullptr);
/// All bytes in these files and folders. Links count nothing, and are not followed.
qint64 weigh(const QStringList &paths, const std::atomic_bool &stop);
/// What can still be put where this folder is, less what the device needs to go on working.
qint64 room(const QString &folder);

/// The name, or "name (2)" and so on, that is still free in this folder.
QString freeName(const QString &folder, const QString &name);
/// Whether a file can have this name.
Why nameFits(const QString &name);
/// Whether FOLDER is PATH or lies in it.
bool inside(const QString &folder, const QString &path);

/// A new empty folder, to make something in that is to end up in FOLDER. It is remembered, and
/// clean() removes what a power cut left there.
QString workshop(const QString &folder);
void leave(const QString &workshop);
void clean();
/// Moves what is finished in a workshop to its place.
Result land(const QString &made, const QString &folder);

Result copy(const QString &from, const QString &folder, Meter &meter);
/// To another disk it is copied, and the original goes to the bin.
Result move(const QString &from, const QString &folder, Meter &meter);
Result rename(const QString &path, const QString &name);
Result makeFolder(const QString &folder, const QString &name);

/// Gives where it is in the bin.
Result toBin(const QString &path);
/// Back to where it was, or beside what is there now.
Result fromBin(const QString &path);
QList<Binned> bin();
/// For good.
Result erase(const Binned &binned);

}
