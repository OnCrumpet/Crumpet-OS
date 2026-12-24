#include "disk.h"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <memory>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace disk {

static QByteArray raw(const QString &path) { return QFile::encodeName(path); }

static Result wrong(const QString &path, int error = errno)
{
    const Why why = error == ENOSPC || error == EDQUOT ? Why::Full
        : error == EACCES || error == EPERM || error == EROFS ? Why::NotAllowed
        : error == ENOENT || error == ENODEV || error == ENXIO ? Why::Gone
        : error == ENAMETOOLONG ? Why::BadName : Why::Other;
    return {why, path, QString::fromLocal8Bit(std::strerror(error))};
}

/// Also true for a link that leads nowhere, which has its name all the same.
static bool there(const QString &path)
{
    struct stat about;
    return lstat(raw(path).constData(), &about) == 0;
}

/// Fails with EEXIST rather than take the place of something.
static int renameOnly(const QString &from, const QString &to)
{
    if (renameat2(AT_FDCWD, raw(from).constData(), AT_FDCWD, raw(to).constData(), RENAME_NOREPLACE) == 0)
        return 0;
    if (errno != EINVAL && errno != ENOSYS)
        return errno;
    // EINVAL is also what a folder gets that is moved into itself. Not every kind of disk knows how
    // to do the above.
    if (there(to))
        return EEXIST;
    return ::rename(raw(from).constData(), raw(to).constData()) == 0 ? 0 : errno;
}

static dev_t deviceOf(const QString &path)
{
    struct stat about;
    return stat(raw(path).constData(), &about) == 0 ? about.st_dev : 0;
}

QList<Entry> list(const QString &folder, bool hidden, Result *result)
{
    QList<Entry> all;
    const QDir here(folder);
    if (result) {
        *result = {};
        if (access(raw(folder).constData(), R_OK | X_OK) != 0)
            *result = wrong(folder);
    }
    QDirIterator items(folder, QDir::AllEntries | QDir::NoDotAndDotDot | (hidden ? QDir::Hidden | QDir::System : QDir::Filter(0)));
    while (items.hasNext()) {
        const QFileInfo item = items.nextFileInfo();
        all << Entry{item.filePath(), item.fileName(), item.isDir(), item.isDir() ? 0 : item.size(), item.lastModified(), item.birthTime()};
    }
    return all;
}

qint64 weigh(const QStringList &paths, const std::atomic_bool &stop)
{
    qint64 bytes = 0;
    for (const QString &path : paths) {
        const QFileInfo top(path);
        if (top.isSymLink())
            continue;
        if (!top.isDir()) {
            bytes += top.size();
            continue;
        }
        QDirIterator items(path, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
        while (items.hasNext() && !stop)
            bytes += items.nextFileInfo().size();
    }
    return bytes;
}

static Result canLeave(const QByteArray &path, const QString &never, const std::atomic_bool &stop)
{
    const QString shown = QFile::decodeName(path), name = shown.section(u'/', -1);
    if (QFile::encodeName(shown) != path || std::any_of(name.cbegin(), name.cend(), [&](QChar c) { return never.contains(c); }))
        return {Why::BadName, shown, {}};
    struct stat about;
    if (lstat(path.constData(), &about) != 0)
        return wrong(shown);
    const bool folder = S_ISDIR(about.st_mode);
    // What a link leads to is copied, and that works with files only.
    if (S_ISLNK(about.st_mode) && stat(path.constData(), &about) != 0)
        return wrong(shown);
    if (!folder && !S_ISREG(about.st_mode)) // KIO would wait for ever at a pipe.
        return wrong(shown, EPERM);
    if (access(path.constData(), folder ? R_OK | X_OK : R_OK) != 0)
        return wrong(shown);
    if (!folder)
        return {};
    std::error_code error;
    std::filesystem::directory_iterator items(path.toStdString(), error);
    for (; !error && !stop && items != std::filesystem::directory_iterator(); items.increment(error))
        if (const Result one = canLeave(QByteArray::fromStdString(items->path().string()), never, stop); !one)
            return one;
    return error ? wrong(shown, error.value()) : Result{};
}

Result canLeave(const QString &path, const QString &never, const std::atomic_bool &stop) { return canLeave(raw(path), never, stop); }

qint64 room(const QString &folder)
{
    struct statvfs about;
    if (statvfs(raw(folder).constData(), &about) != 0)
        return -1;
    // As much as what phones send leaves free, see remote/.
    return qint64(about.f_bavail) * qint64(about.f_frsize) - 1000'000'000;
}

QString freeName(const QString &folder, const QString &name)
{
    const QDir here(folder);
    if (!there(here.filePath(name)))
        return name;
    const bool isFolder = QFileInfo(here.filePath(name)).isDir();
    for (int number = 2;; ++number)
        if (const QString next = numbered(name, isFolder, number); !there(here.filePath(next)))
            return next;
}

QString numbered(const QString &name, bool isFolder, int number)
{
    // "film.tar.gz" becomes "film (2).tar.gz", but "Mr. Bean" is no file type.
    qsizetype dot = isFolder ? -1 : name.lastIndexOf(u'.');
    if (dot > 4 && name.first(dot).endsWith(".tar"_L1))
        dot -= 4;
    if (dot <= 0 || name.size() - dot > 12 || name.sliced(dot).contains(u' '))
        dot = name.size();
    QString start = name.first(dot);
    const QString end = name.sliced(dot), more = u" (%1)"_s.arg(number);
    while (!start.isEmpty() && raw(start + more + end).size() > NAME_MAX)
        start.chop(start.back().isLowSurrogate() ? 2 : 1);
    return start + more + end;
}

Why nameFits(const QString &name, const QString &was)
{
    // One that starts with a dot would not be seen any more. If it was not before, that is fine.
    if (name.trimmed().isEmpty() || name == "."_L1 || name == ".."_L1 || (name.startsWith(u'.') && !was.startsWith(u'.')) || name.contains(u'/') || name.contains(QChar(0)) || raw(name).size() > NAME_MAX)
        return Why::BadName;
    return Why::Fine;
}

bool inside(const QString &folder, const QString &path)
{
    const QString in = QFileInfo(folder).canonicalFilePath(), of = QFileInfo(path).canonicalFilePath();
    return !of.isEmpty() && (in == of || in.startsWith(of + u'/'));
}

// Where a workshop is, one in a line, so that it can be found after a power cut.
static QString notes() { return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/crumpet-files/unfinished"_s; }
static const QString workshopName = u".crumpet-files-"_s;

static QStringList noted()
{
    QFile file(notes());
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).split(u'\n', Qt::SkipEmptyParts) : QStringList();
}

static QMutex noting; // Copies on this device and on the network are noted from two threads.

static bool note(const QStringList &workshops)
{
    QDir().mkpath(QFileInfo(notes()).path());
    QSaveFile file(notes());
    return file.open(QIODevice::WriteOnly) && file.write(workshops.join(u'\n').toUtf8() + '\n') > 0 && file.commit();
}

QString newWorkshopName() { return workshopName + QUuid::createUuid().toString(QUuid::Id128).first(12); }

void remember(const QString &address)
{
    const QMutexLocker lock(&noting);
    note(noted() << address);
}

void forget(const QString &address)
{
    const QMutexLocker lock(&noting);
    QStringList left = noted();
    if (left.removeAll(address))
        note(left);
}

QStringList remembered()
{
    const QMutexLocker lock(&noting);
    QStringList all = noted();
    all.removeIf([](const QString &one) { return one.startsWith(u'/') || !one.section(u'/', -1).startsWith(workshopName); });
    return all;
}

/// With all that is in it. The standard library opens every folder without following a link, also
/// one that is put there in this moment. Qt follows the first.
static bool removeAll(const QString &path)
{
    std::error_code error;
    std::filesystem::remove_all(raw(path).toStdString(), error);
    return !error;
}

// Not "self", as for copies from the network another program goes there.
QString Workshop::in() const { return u"/proc/%1/fd/%2"_s.arg(getpid()).arg(file); }

Workshop::~Workshop()
{
    if (file >= 0)
        close(file);
}

std::shared_ptr<Workshop> workshop(const QString &folder)
{
    // Beside where it will be, so that the last step is a rename, which happens at once or not at all.
    const auto place = std::make_shared<Workshop>(QDir(folder).absoluteFilePath(newWorkshopName()));
    if (place->path.contains(u'\n'))
        return nullptr;
    remember(place->path);
    if (::mkdir(raw(place->path).constData(), 0700) == 0)
        place->file = open(raw(place->path).constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (place->file >= 0)
        return place;
    const int error = errno;
    leave(place->path);
    errno = error;
    return nullptr;
}

void leave(const QString &workshop)
{
    if (workshop.startsWith(u'/') && QFileInfo(workshop).fileName().startsWith(workshopName) && (removeAll(workshop) || !there(workshop)))
        forget(workshop);
}

void clean()
{
    QStringList left;
    {
        const QMutexLocker lock(&noting);
        left = noted();
    }
    for (const QString &workshop : std::as_const(left))
        leave(workshop);
}

Result land(const QString &made, const QString &folder)
{
    // All of it is on the disk before it gets its name. Else a power cut leaves an empty file.
    if (const int file = open(raw(folder).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC); file >= 0) {
        const bool written = syncfs(file) == 0;
        const int error = errno;
        close(file);
        if (!written)
            return wrong(made, error);
    } else {
        return wrong(folder);
    }
    const QString name = QFileInfo(made).fileName();
    for (;;) {
        const QString to = QDir(folder).absoluteFilePath(freeName(folder, name));
        const int error = renameOnly(made, to);
        if (!error)
            return {Why::Fine, to, {}};
        if (error != EEXIST)
            return wrong(name, error);
    }
}

struct Open {
    int file;
    explicit Open(int file) : file(file) {}
    ~Open() { if (file >= 0) close(file); }
    Q_DISABLE_COPY_MOVE(Open)
};

// These two know names as the disk does. Some old ones are no proper text: Qt leaves them out when it
// lists a folder, and then nobody would hear that they are missing in the copy.
static QString shown(const QByteArray &path) { return QFile::decodeName(path); }

static Result copyFile(const QByteArray &from, const QByteArray &to, Meter &meter)
{
    // Not to wait for ever at something that only looks like a file.
    const Open in(open(from.constData(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    struct stat about;
    if (in.file < 0 || fstat(in.file, &about) != 0)
        return wrong(shown(from));
    if (!S_ISREG(about.st_mode))
        return wrong(shown(from), EPERM);
    struct stat there;
    const Open out(open(to.constData(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600));
    if (out.file < 0 || fstat(out.file, &there) != 0)
        return wrong(shown(to));
    constexpr size_t piece = 16 << 20;
    bool quick = true; // The disk does it itself, some without using room.
    std::unique_ptr<char[]> buffer;
    for (;;) {
        if (meter.stop)
            return {Why::Stopped, {}, {}};
        ssize_t got = -1;
        if (quick) {
            got = copy_file_range(in.file, nullptr, out.file, nullptr, piece, 0);
            // Some file systems say that there is nothing where there is something.
            if (got < 0 || (got == 0 && lseek(in.file, 0, SEEK_CUR) == 0))
                quick = false;
        }
        if (!quick) {
            if (!buffer)
                buffer = std::make_unique<char[]>(1 << 20);
            got = read(in.file, buffer.get(), 1 << 20);
            if (got < 0 && errno == EINTR)
                continue;
            if (got < 0)
                return wrong(shown(from));
            for (ssize_t done = 0; done < got;) {
                const ssize_t put = write(out.file, buffer.get() + done, size_t(got - done));
                if (put < 0 && errno == EINTR)
                    continue;
                if (put < 0)
                    return wrong(shown(from));
                done += put;
            }
        }
        if (got == 0)
            break;
        meter.bytes += got;
    }
    // A stick says that every file on it is a program.
    const mode_t mode = about.st_dev == there.st_dev ? about.st_mode & 0777 : 0644;
    const timespec times[] = {about.st_atim, about.st_mtim};
    if (fchmod(out.file, mode | 0600) != 0 || futimens(out.file, times) != 0)
        return wrong(shown(from));
    return {};
}

static Result copyTree(const QByteArray &from, const QByteArray &to, Meter &meter)
{
    if (meter.stop)
        return {Why::Stopped, {}, {}};
    struct stat about;
    if (lstat(from.constData(), &about) != 0)
        return wrong(shown(from));
    if (S_ISLNK(about.st_mode)) {
        QByteArray target(PATH_MAX, 0);
        const ssize_t size = readlink(from.constData(), target.data(), size_t(target.size() - 1));
        if (size < 0 || symlink(target.first(size).constData(), to.constData()) != 0)
            return wrong(shown(from));
        return {};
    }
    if (!S_ISDIR(about.st_mode))
        return copyFile(from, to, meter);
    if (::mkdir(to.constData(), 0755) != 0)
        return wrong(shown(to));
    std::error_code error;
    std::filesystem::directory_iterator items(from.toStdString(), error);
    for (; !error && items != std::filesystem::directory_iterator(); items.increment(error)) {
        const QByteArray name = '/' + QByteArray::fromStdString(items->path().filename().string());
        if (const Result one = copyTree(from + name, to + name, meter); !one)
            return one;
    }
    if (error)
        return wrong(shown(from), error.value());
    const timespec times[] = {about.st_atim, about.st_mtim};
    utimensat(AT_FDCWD, to.constData(), times, 0); // Only for how it looks.
    return {};
}

Result copy(const QString &from, const QString &folder, Meter &meter)
{
    if (!QFileInfo(from).isSymLink() && QFileInfo(from).isDir() && inside(folder, from))
        return {Why::IntoItself, from, {}};
    const auto shop = workshop(folder);
    if (!shop)
        return wrong(folder, errno ? errno : EACCES);
    const QString made = shop->in() + u'/' + QFileInfo(from).fileName();
    Result result = copyTree(raw(from), raw(made), meter);
    if (result && meter.stop)
        result = {Why::Stopped, from, {}};
    if (result)
        result = land(made, folder);
    leave(shop->path);
    return result;
}

Result move(const QString &from, const QString &folder, Meter &meter)
{
    if (!QFileInfo(from).isSymLink() && QFileInfo(from).isDir() && inside(folder, from))
        return {Why::IntoItself, from, {}};
    const QFileInfo item(from);
    if (QFileInfo(item.path()).canonicalFilePath() == QFileInfo(folder).canonicalFilePath())
        return {Why::Fine, from, {}}; // It is there already.
    if (deviceOf(item.path()) == deviceOf(folder)) {
        for (;;) {
            const QString to = QDir(folder).absoluteFilePath(freeName(folder, item.fileName()));
            const int error = renameOnly(from, to);
            if (!error)
                return {Why::Fine, to, {}};
            if (error == EXDEV)
                break;
            if (error != EEXIST)
                return wrong(from, error);
        }
    }
    Result result = copy(from, folder, meter);
    if (!result)
        return result;
    if (const Result gone = toBin(from); gone.why == Why::Full)
        result.kept = true;
    else if (!gone)
        return {gone.why, from, gone.detail};
    return result;
}

Result rename(const QString &path, const QString &name, bool back)
{
    if (nameFits(name, back ? name : QFileInfo(path).fileName()) != Why::Fine)
        return {Why::BadName, name, {}};
    const QString to = QFileInfo(path).dir().absoluteFilePath(name);
    if (to == path)
        return {Why::Fine, to, {}};
    if (const int error = renameOnly(path, to))
        return error == EEXIST ? Result{Why::Taken, name, {}} : wrong(path, error);
    return {Why::Fine, to, {}};
}

Result makeFolder(const QString &folder, const QString &name)
{
    if (nameFits(name) != Why::Fine)
        return {Why::BadName, name, {}};
    const QString to = QDir(folder).absoluteFilePath(name);
    if (::mkdir(raw(to).constData(), 0755) != 0)
        return errno == EEXIST ? Result{Why::Taken, name, {}} : wrong(folder);
    return {Why::Fine, to, {}};
}

static QString infoOf(const QString &binned)
{
    const QFileInfo item(binned);
    return QFileInfo(item.path()).path() + u"/info/"_s + item.fileName() + u".trashinfo"_s;
}

static QString homeBin() { return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/Trash"_s; }

/// Reads where it was and when it was deleted.
static bool readInfo(const QString &binned, QString *from, QDateTime *when)
{
    QFile file(infoOf(binned));
    if (!file.open(QIODevice::ReadOnly) || file.readLine().trimmed() != "[Trash Info]")
        return false;
    while (!file.atEnd()) {
        const QByteArray line = file.readLine().trimmed();
        if (line.startsWith("Path=") && from->isEmpty()) {
            const QString path = QFile::decodeName(QByteArray::fromPercentEncoding(line.mid(5)));
            // On another disk it is given from the top of that one.
            *from = path.startsWith(u'/') ? path : QDir(QFileInfo(QFileInfo(binned).path()).path() + u"/.."_s).absoluteFilePath(path);
        } else if (line.startsWith("DeletionDate=")) {
            *when = QDateTime::fromString(QString::fromLatin1(line.mid(13)), Qt::ISODate);
        }
    }
    return !from->isEmpty();
}

Result toBin(const QString &path)
{
    if (!there(path))
        return wrong(path, ENOENT);
    // Without this folder Qt looks for a bin at the top of the disk, where people may not write.
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation));
    QFile file(path);
    if (!file.moveToTrash()) {
        // The bin writes a note first on where the file was. Less than this is no room for that.
        struct statvfs about;
        if (statvfs(raw(path).constData(), &about) == 0 && qint64(about.f_bavail) * qint64(about.f_frsize) < 1'000'000)
            return wrong(path, ENOSPC);
        return {file.error() == QFile::PermissionsError ? Why::NotAllowed : Why::Other, path, file.errorString()};
    }
    return {Why::Fine, file.fileName(), {}};
}

Result fromBin(const QString &path)
{
    QString from;
    QDateTime when;
    if (!there(path))
        return wrong(path, ENOENT);
    // Another program or a power cut may have left it without a note. Then nobody knows where it was.
    if (!readInfo(path, &from, &when))
        from = QDir::home().filePath(QFileInfo(path).fileName());
    const QFileInfo was(QDir::cleanPath(from));
    // The folder it was in may be gone too.
    if (!QDir().mkpath(was.path()))
        return wrong(was.path(), EACCES);
    for (;;) {
        const QString to = was.dir().absoluteFilePath(freeName(was.path(), was.fileName()));
        const int error = renameOnly(path, to);
        if (error == EEXIST)
            continue;
        if (error)
            return wrong(path, error);
        QFile::remove(infoOf(path));
        return {Why::Fine, to, {}};
    }
}

QList<Binned> bin()
{
    QList<Binned> all;
    const auto items = list(homeBin() + u"/files"_s, true);
    for (const Entry &item : items) {
        Binned one{item.path, {}, {}, item.folder, item.size};
        if (!readInfo(item.path, &one.from, &one.when)) { // Another program may have left it so.
            one.from = QDir::home().filePath(item.name);
            one.when = item.changed;
        }
        all << one;
    }
    return all;
}

Result erase(const Binned &binned)
{
    // Only ever what is in a bin.
    if (QFileInfo(binned.path).path() != homeBin() + u"/files"_s)
        return wrong(binned.path, EPERM);
    if (const Result gone = destroy(binned.path); !gone)
        return gone;
    QFile::remove(infoOf(binned.path));
    return {};
}

Result destroy(const QString &path)
{
    if (!there(path))
        return wrong(path, ENOENT);
    return removeAll(path) ? Result{} : wrong(path, EACCES);
}

}
