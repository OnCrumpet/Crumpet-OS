#include "keeper.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QStorageInfo>
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace Qt::StringLiterals;
using place::Shelf;

qint64 (*Keeper::room)(const QString &) = [](const QString &folder) { return QStorageInfo(folder).bytesAvailable(); };
bool (*Keeper::sync)(int) = [](int file) { return ::syncfs(file) == 0; };
bool (*Keeper::hasContacts)() = [] { return !QStandardPaths::locate(QStandardPaths::ApplicationsLocation, u"org.kde.phonebook.desktop"_s).isEmpty(); };

// On the same disk as what it is for, or it could not get its name in one step.
static QString cornerOf(Shelf shelf)
{
    // Not among the contacts: KPeople looks at whatever changes there.
    if (shelf == Shelf::Contacts)
        return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/crumpet-movein"_s;
    return place::folderOf(shelf) + u"/.crumpet-movein"_s;
}

static constexpr auto shelves = {Shelf::Pictures, Shelf::Videos, Shelf::Music, Shelf::Documents, Shelf::Downloads, Shelf::Desktop, Shelf::Contacts};

/// How often the same name is looked at before it is given up.
static constexpr int mostAgain = 1000;

Keeper::Keeper(QObject *parent)
    : QObject(parent)
    , m_soon(this)
{
    m_soon.setSingleShot(true);
    m_soon.setInterval(400);
    connect(&m_soon, &QTimer::timeout, this, &Keeper::settle);
}

Keeper::~Keeper()
{
    leave();
}

void Keeper::tidy()
{
    for (const Shelf shelf : shelves) {
        QDir corner(cornerOf(shelf));
        for (const QString &name : corner.entryList({u"*.part"_s}, QDir::Files | QDir::Hidden))
            corner.remove(name);
        QDir().rmdir(corner.path()); // Only if nothing else is in it.
    }
}

static qint64 whenOf(const struct stat &about)
{
    return about.st_mtim.tv_sec * 1000 + about.st_mtim.tv_nsec / 1'000'000;
}

void Keeper::check(const QJsonArray &files, qint64 weight)
{
    waiting -= weight;
    QJsonArray want, have;
    qint64 free = -1;
    for (const QJsonValue &one : files) {
        const auto shelf = place::shelfOf(one[u"shelf"].toString());
        const auto path = place::safePath(one[u"path"].toString());
        const qint64 size = one[u"size"].toInteger(-1), when = one[u"when"].toInteger();
        bool here = false;
        if (shelf && path && *shelf != Shelf::Contacts) {
            const QString folder = place::folderOf(*shelf);
            if (free < 0) {
                QDir().mkpath(folder);
                free = std::max(0LL, room(folder) - leaveFree);
            }
            const QFileInfo place(folder + u'/' + *path);
            for (int again = 1; again < mostAgain && !here; ++again) {
                struct stat about;
                if (::lstat(QFile::encodeName(place.path() + u'/' + place::another(place.fileName(), again)).constData(), &about) != 0)
                    break;
                here = S_ISREG(about.st_mode) && about.st_size == size && when > 0 && whenOf(about) == when;
            }
        }
        (here ? have : want) << one[u"i"].toInt();
    }
    Q_EMIT checked(want, have, free);
}

void Keeper::drop()
{
    if (!m_file)
        return;
    // Its own remove() leaves it there if the disk did not take the last of it.
    m_file.reset();
    QFile::remove(m_now.temp);
}

void Keeper::refuse(int id, const QString &why)
{
    drop();
    clear();
    Q_EMIT refused(id, why);
}

void Keeper::begin(int id, const QString &shelfWord, const QString &path, qint64 size, qint64 when, qint64 weight)
{
    waiting -= weight;
    if (m_file)
        stop();
    auto shelf = place::shelfOf(shelfWord);
    const auto safe = place::safePath(path);
    if (!shelf || !safe || size < 0)
        return refuse(id, u"name"_s);
    if (shelf == Shelf::Contacts && !hasContacts())
        shelf = Shelf::Documents; // For whichever app someone reads them with.
    const QFileInfo place(place::folderOf(*shelf) + u'/' + *safe);
    m_now = {id, *shelf, cornerOf(*shelf) + u"/%1.part"_s.arg(QRandomGenerator::system()->generate64(), 16, 16, QChar(u'0')), place.path(), place.fileName(), size, when};
    m_written = 0;
    if (!QDir().mkpath(cornerOf(*shelf)))
        return refuse(id, u"disk"_s);
    if (room(cornerOf(*shelf)) - leaveFree < size)
        return refuse(id, u"room"_s);
    m_file = std::make_unique<QFile>(m_now.temp);
    if (!m_file->open(QFile::WriteOnly | QFile::NewOnly)) {
        m_file.reset();
        return refuse(id, u"disk"_s);
    }
    if (size == 0)
        whole();
}

void Keeper::take(const QByteArray &part, qint64 weight)
{
    waiting -= weight;
    // The old device can be ahead of an answer that said no. It still has to hear that these came.
    Q_EMIT got(part.size());
    if (!m_file)
        return;
    // Something else may have filled it in the meantime, like an app that is being added.
    if (room(cornerOf(m_now.shelf)) - part.size() < leaveFree)
        return refuse(m_now.id, u"room"_s);
    if (m_written + part.size() > m_now.size || m_file->write(part) != part.size())
        return refuse(m_now.id, u"disk"_s);
    m_written += part.size();
    if (m_written == m_now.size)
        whole();
}

void Keeper::stop(qint64 weight)
{
    waiting -= weight;
    drop();
    clear();
}

void Keeper::whole()
{
    const bool written = m_file->flush();
    if (written && m_now.when > 0) {
        const timespec times[2] = {{0, UTIME_NOW}, {time_t(m_now.when / 1000), long(m_now.when % 1000) * 1'000'000}};
        ::futimens(m_file->handle(), times); // Without it, it only looks as if it were from today.
    }
    if (!written)
        return refuse(m_now.id, u"disk"_s);
    m_file->close();
    m_file.reset();
    m_whole << m_now;
    m_unsafe += m_now.size;
    if (m_whole.size() >= 200 || m_unsafe >= 64 * 1024 * 1024)
        settle();
    else if (!m_soon.isActive())
        m_soon.start();
}

static bool syncFolder(const QString &folder)
{
    const int file = ::open(QFile::encodeName(folder).constData(), O_RDONLY | O_CLOEXEC | O_DIRECTORY);
    const bool there = file >= 0 && Keeper::sync(file);
    if (file >= 0)
        ::close(file);
    return there;
}

void Keeper::settle()
{
    m_soon.stop();
    if (m_whole.isEmpty())
        return;
    const QList<One> ones = std::exchange(m_whole, {});
    m_unsafe = 0;
    // The person may have folders on different disks. Each is asked once, by one file on it.
    QHash<dev_t, bool> disks;
    QHash<dev_t, QString> corners;
    QList<std::pair<int, dev_t>> done;
    QMap<Shelf, int> what;
    int same = 0;
    for (const One &one : ones) {
        const int file = ::open(QFile::encodeName(one.temp).constData(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
        struct stat about = {};
        bool safe = file >= 0 && ::fstat(file, &about) == 0;
        if (safe && !disks.contains(about.st_dev)) {
            disks[about.st_dev] = sync(file);
            corners[about.st_dev] = cornerOf(one.shelf);
        }
        safe = safe && disks[about.st_dev];
        if (file >= 0)
            ::close(file);
        const int put = !safe ? 0 : one.shelf == Shelf::Contacts ? putContacts(one) : this->put(one);
        if (!put) {
            QFile::remove(one.temp);
            Q_EMIT refused(one.id, u"disk"_s);
            continue;
        }
        done << std::pair{one.id, about.st_dev};
        if (one.shelf == Shelf::Contacts && put > 1) {
            what[one.shelf] += put - 1;
        } else if (one.shelf == Shelf::Contacts || put == 2) {
            ++same;
        } else {
            ++what[one.shelf];
        }
    }
    // The names have to be on the disk too before the old device hears that all is well.
    for (auto it = corners.cbegin(); it != corners.cend(); ++it)
        disks[it.key()] = disks[it.key()] && syncFolder(it.value());
    QJsonArray ids;
    for (const auto &[id, disk] : std::as_const(done)) {
        if (disks[disk])
            ids << id;
        else
            Q_EMIT refused(id, u"disk"_s);
    }
    clear();
    if (ids.isEmpty())
        return;
    QJsonObject counts;
    for (auto it = what.cbegin(); it != what.cend(); ++it)
        counts[place::wordFor(it.key())] = it.value();
    Q_EMIT kept(ids, same, counts);
}

static bool alike(const QString &one, const QString &other)
{
    const QFileInfo about(other);
    if (about.isSymLink() || !about.isFile())
        return false;
    QFile a(one), b(other);
    if (!a.open(QFile::ReadOnly) || !b.open(QFile::ReadOnly) || a.size() != b.size())
        return false;
    while (!a.atEnd()) {
        const QByteArray part = a.read(1024 * 1024);
        if (part.isEmpty() || part != b.read(1024 * 1024))
            return false;
    }
    return true;
}

int Keeper::put(const One &one)
{
    // Someone may have linked a folder in there to one of those that are not for this.
    if (!QDir().mkpath(one.folder) || !place::isOpen(one.folder))
        return 0;
    const QByteArray from = QFile::encodeName(one.temp);
    for (int again = 1; again < mostAgain; ++again) {
        const QString place = one.folder + u'/' + place::another(one.name, again);
        // It never replaces one that is there, not even one that came at this very moment.
        if (::renameat2(AT_FDCWD, from.constData(), AT_FDCWD, QFile::encodeName(place).constData(), RENAME_NOREPLACE) == 0)
            return 1;
        if (errno != EEXIST)
            return 0;
        if (alike(one.temp, place)) {
            QFile::remove(one.temp);
            return 2;
        }
    }
    return 0;
}

/// One more than how many contacts are new, as 0 is for "it did not work".
int Keeper::putContacts(const One &one)
{
    QFile file(one.temp);
    // With pictures in it, an address book can be large, but not like this.
    if (one.size > 256LL * 1024 * 1024 || !file.open(QFile::ReadOnly))
        return 0;
    const QList<QByteArray> cards = place::cards(file.readAll());
    file.close();
    const QString folder = place::folderOf(Shelf::Contacts);
    if (cards.isEmpty() || !QDir().mkpath(folder))
        return 0;
    // Each takes up at least one block, however short it is.
    if (cards.size() > 50'000 || room(folder) - leaveFree < one.size + cards.size() * 4096)
        return 0;
    // First all of them are written, then made sure of once, then they get their names.
    QList<std::pair<QString, QString>> ready;
    bool good = true;
    for (const QByteArray &card : cards) {
        // Named after what is in it. So the same contact comes once, also when someone changed it here.
        const QString name = QString::fromLatin1(QCryptographicHash::hash(card, QCryptographicHash::Sha256).toHex().first(32)) + u".vcf"_s;
        if (QFile::exists(folder + u'/' + name))
            continue;
        QFile part(cornerOf(Shelf::Contacts) + u'/' + name + u".part"_s);
        good = good && part.open(QFile::WriteOnly | QFile::Truncate) && part.write(card) == card.size() && part.flush();
        ready << std::pair{part.fileName(), folder + u'/' + name};
    }
    good = good && (ready.isEmpty() || syncFolder(cornerOf(Shelf::Contacts)));
    int came = 0;
    for (const auto &[from, to] : std::as_const(ready)) {
        if (good && ::renameat2(AT_FDCWD, QFile::encodeName(from).constData(), AT_FDCWD, QFile::encodeName(to).constData(), RENAME_NOREPLACE) == 0) {
            ++came;
            continue;
        }
        good = good && errno == EEXIST; // Twice in the same file.
        QFile::remove(from);
    }
    if (!good)
        return 0;
    QFile::remove(one.temp);
    return came + 1;
}

void Keeper::clear()
{
    if (!m_file && m_whole.isEmpty())
        for (const Shelf shelf : shelves)
            QDir().rmdir(cornerOf(shelf));
}

void Keeper::turn(int visit)
{
    leave();
    Q_EMIT turned(visit);
}

void Keeper::leave()
{
    stop();
    settle();
}
