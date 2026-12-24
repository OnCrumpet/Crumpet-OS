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
#include <memory>

namespace disk {

enum class Why { Fine, Stopped, Full, NotAllowed, Gone, IntoItself, BadName, Taken, Other };

struct Result {
    Why why = Why::Fine;
    QString path;   // Where it is now, or what went wrong with which file.
    QString detail; // In the system's words, for Why::Other.
    bool kept = false; // Moved, but the original is still there too: there is no room for it in the bin.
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
/// Whether all in it can be read and has a name without the letters in NEVER. For other programs that
/// copy: they may leave out in silence what they cannot see.
Result canLeave(const QString &path, const QString &never, const std::atomic_bool &stop);
/// What can still be put where this folder is, less what the device needs to go on working.
qint64 room(const QString &folder);

/// The name, or "name (2)" and so on, that is still free in this folder.
QString freeName(const QString &folder, const QString &name);
QString numbered(const QString &name, bool isFolder, int number);
/// Whether a file that is called WAS can be called NAME from now on.
Why nameFits(const QString &name, const QString &was = {});
/// Whether FOLDER is PATH or lies in it.
bool inside(const QString &folder, const QString &path);

/// A new empty folder, to make something in that is to end up in another one. Others can write to
/// that one, also apps that may see nothing else, and could put a link in place of this. So it is
/// held open and used as IN(), which stays the same folder whatever happens to its name.
struct Workshop {
    QString path;
    int file = -1;
    QString in() const;
    explicit Workshop(const QString &path) : path(path) {}
    ~Workshop();
    Q_DISABLE_COPY_MOVE(Workshop)
};
/// Null if there can be none. It is remembered, and clean() removes what a power cut left there.
std::shared_ptr<Workshop> workshop(const QString &folder);
void leave(const QString &workshop);
void clean();
/// Moves what is finished in a workshop to its place.
Result land(const QString &made, const QString &folder);

/// Workshops on other computers, which only their own app can clear away.
QString newWorkshopName();
void remember(const QString &address);
void forget(const QString &address);
QStringList remembered();

Result copy(const QString &from, const QString &folder, Meter &meter);
/// To another disk it is copied, and the original goes to the bin. If that is full, it stays: see KEPT.
Result move(const QString &from, const QString &folder, Meter &meter);
/// BACK: to a name it had before, whatever that was.
Result rename(const QString &path, const QString &name, bool back = false);
Result makeFolder(const QString &folder, const QString &name);

/// Gives where it is in the bin. Why::Full if the disk is too full even for that.
Result toBin(const QString &path);
/// Back to where it was, or beside what is there now.
Result fromBin(const QString &path);
QList<Binned> bin();
/// For good.
Result erase(const Binned &binned);
/// The same for what is not in the bin. A link is removed, not what it leads to.
Result destroy(const QString &path);

}
