#include "library.h"
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QLocale>
#include <QStandardPaths>
#include <algorithm>

using namespace Qt::StringLiterals;
using namespace reading;

static constexpr int mostItems = 200'000, deepest = 16;

Library::Library(QObject *parent)
    : QObject(parent), m_settings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-photos.conf"_s, QSettings::IniFormat)
{
    // This device and a stick. A second stick waits.
    m_pool.setMaxThreadCount(2);
    m_oldestFirst = m_settings.value("oldestFirst", false).toBool();
    // Someone who sends fifty photos from a phone does not want the page to move fifty times.
    m_changed.setSingleShot(true);
    m_changed.setInterval(1500);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_changed, qOverload<>(&QTimer::start));
    connect(&m_changed, &QTimer::timeout, this, [this] {
        if (const Place *here = place(u"device"_s))
            look(*here, true);
    });
    Place here{.id = u"device"_s, .name = tr("This device")};
    for (const auto where : {QStandardPaths::PicturesLocation, QStandardPaths::MoviesLocation, QStandardPaths::DownloadLocation}) {
        const QString folder = QStandardPaths::writableLocation(where);
        // Where the folder is not set up, the answer is the person's whole home.
        if (!folder.isEmpty() && folder != QDir::homePath() && !here.folders.contains(folder))
            here.folders << folder;
    }
    here.folders << QDir::homePath() + u"/DCIM"_s;
    look(here);
    connect(&m_drives, &Drives::changed, this, &Library::drivesChanged);
    connect(&m_drives, &Drives::cannotOpen, this, [this](const QString &name, const QString &why) {
        qWarning() << "Cannot open" << name << why;
        Q_EMIT cannotOpen(name);
    });
}

Library::~Library()
{
    for (const Place &place : std::as_const(m_places))
        *place.stop = true;
    m_pool.waitForDone();
}

void Library::show(const QString &path)
{
    const QFileInfo file(path);
    const QString folder = file.isDir() ? file.absoluteFilePath() : file.absolutePath();
    m_places.removeIf([](const Place &one) {
        const bool before = one.id.startsWith("asked:"_L1);
        if (before)
            *one.stop = true;
        return before;
    });
    m_asked = file.isDir() ? QString() : file.absoluteFilePath();
    look({.id = u"asked:"_s + folder, .name = QFileInfo(folder).fileName(), .folders = {folder}});
    m_place = m_places.last().id;
    m_folder.clear();
    refresh();
}

Library::Place *Library::place(const QString &id)
{
    const auto found = std::find_if(m_places.begin(), m_places.end(), [&](const Place &one) { return one.id == id; });
    return found == m_places.end() ? nullptr : &*found;
}

void Library::drivesChanged()
{
    const QList<Drive> drives = m_drives.list();
    QString gone;
    m_places.removeIf([&](const Place &place) {
        if (!place.id.startsWith("/org/"_L1) || std::any_of(drives.begin(), drives.end(), [&](const Drive &drive) { return drive.id == place.id && place.folders.contains(drive.path); }))
            return false;
        *place.stop = true;
        if (place.id == m_place)
            gone = place.name;
        return true;
    });
    for (const Drive &drive : drives)
        if (!place(drive.id))
            look({.id = drive.id, .name = drive.name, .folders = {drive.path}});
    Q_EMIT placesChanged();
    if (!gone.isEmpty()) {
        close();
        Q_EMIT lost(gone);
    }
}

static qint64 dateOf(const Item &item)
{
    QFile file(item.path);
    QDateTime date;
    if (file.open(QIODevice::ReadOnly)) {
        if (item.video) {
            date = dateInVideo(&file);
        } else {
            QByteArray start = file.read(128 * 1024);
            date = dateInPhoto(start);
            if (!date.isValid() && isBoxes(start))
                date = dateInPhoto(start += file.read(12 * 1024 * 1024));
        }
    }
    return date.isValid() ? date.toMSecsSinceEpoch() : item.date;
}

void Library::look(Place place, bool again)
{
    QHash<QString, Item> known;
    if (Place *before = again ? this->place(place.id) : nullptr) {
        *before->stop = true;
        place.stop = before->stop = std::make_shared<std::atomic_bool>(false);
        for (const Album &album : std::as_const(before->albums))
            for (const Item &item : album.items)
                known.insert(item.path, item);
    } else {
        m_places << place;
    }
    m_pool.start([this, place, again, known, asked = m_asked] {
        QList<Item> items;
        QStringList folders;
        struct Folder { QString path, name; int depth; };
        QList<Folder> todo;
        for (const QString &folder : place.folders)
            // What lies loose in Pictures is called that. What lies loose on a stick has no folder.
            todo << Folder{folder, place.folders.size() > 1 ? QFileInfo(folder).fileName() : QString(), 0};
        while (!todo.isEmpty() && items.size() < mostItems) {
            const Folder folder = todo.takeLast();
            folders << folder.path;
            QDirIterator files(folder.path, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks | QDir::Readable);
            while (files.hasNext()) {
                if (*place.stop)
                    return;
                const QFileInfo file = files.nextFileInfo();
                const QString name = file.fileName();
                if (file.isDir()) {
                    // Pictures/Trip and Videos/Trip are one album.
                    const bool top = folder.name.isEmpty() || (folder.depth == 0 && folder.name != "DCIM"_L1);
                    const QString inside = top ? name : folder.name + u'/' + name;
                    if (folder.depth < deepest && !skipFolder(name, inside))
                        todo << Folder{file.filePath(), inside, folder.depth + 1};
                } else if (const Kind kind = kindOf(name); kind != Kind::Nothing && file.size() > 4000) { // Smaller ones are icons.
                    const QDateTime named = dateInName(name);
                    items << Item{file.filePath(), folder.name, kind == Kind::Video, file.size(), (named.isValid() ? named : file.lastModified()).toMSecsSinceEpoch()};
                }
            }
        }
        items = withoutTwins(items);
        // This one is on the screen before the dates of all others are read.
        if (const auto one = std::find_if(items.begin(), items.end(), [&](const Item &item) { return item.path == asked; }); one != items.end())
            one->date = dateOf(*one);
        const auto tell = [&](bool last) { QMetaObject::invokeMethod(this, [this, id = place.id, stop = place.stop, items, folders, last] { found(id, stop, items, folders, last); }); };
        if (!again || items.isEmpty())
            tell(items.isEmpty());
        if (items.isEmpty())
            return;
        for (Item &item : items) {
            if (*place.stop)
                return;
            const auto before = known.constFind(item.path);
            item.date = before != known.constEnd() && before->size == item.size ? before->date : dateOf(item);
        }
        tell(true);
    });
}

void Library::found(const QString &id, const std::shared_ptr<std::atomic_bool> &stop, const QList<Item> &items, const QStringList &folders, bool last)
{
    Place *in = place(id);
    if (!in || in->stop != stop) // Pulled out, and maybe another one is there by now.
        return;
    in->looking = !last;
    // The system allows only so many. A home with more folders than this is looked at when the app starts.
    if (id == "device"_L1 && folders.size() < 2000)
        for (const QString &folder : folders)
            if (QFileInfo::exists(folder) && !m_watcher.directories().contains(folder))
                m_watcher.addPath(folder);
    // Whoever opened one folder, or a file in it, knows it by its name.
    const QString loose = id.startsWith("asked:"_L1) && !in->name.isEmpty() ? in->name : tr("Not in a folder");
    in->albums = albumsOf(items, tr("All photos"), loose, tr("Camera"));
    Q_EMIT placesChanged();
    if (m_place != id)
        return;
    if (m_folder.isEmpty() && !in->albums.isEmpty() && m_open.isEmpty())
        m_folder = in->albums.first().folder;
    refresh();
    if (const int index = m_asked.isEmpty() ? -1 : indexOf(m_asked); index >= 0) {
        m_asked.clear();
        Q_EMIT asked(index);
    }
}

QVariantList Library::places() const
{
    QVariantList list;
    for (const Place &place : m_places) {
        QVariantList albums;
        for (const Album &album : place.albums) {
            // A photo says more than a video's first picture, if there is one.
            const auto photo = std::find_if(album.items.begin(), album.items.end(), [](const Item &item) { return !item.video; });
            const Item &cover = photo == album.items.end() ? album.items.first() : *photo;
            albums << QVariantMap{{u"id"_s, QString(place.id + u'\n' + album.folder)}, {u"name"_s, album.name}, {u"about"_s, album.about},
                {u"count"_s, album.items.size()}, {u"cover"_s, cover.path}, {u"video"_s, cover.video}, {u"turn"_s, m_settings.value(keyOf(cover), 0)}};
        }
        list << QVariantMap{{u"id"_s, place.id}, {u"name"_s, place.name}, {u"looking"_s, place.looking}, {u"albums"_s, albums}};
    }
    return list;
}

void Library::open(const QString &album)
{
    m_place = album.section(u'\n', 0, 0);
    m_folder = album.section(u'\n', 1);
    refresh();
}

void Library::close()
{
    m_place.clear();
    m_folder.clear();
    refresh();
}

void Library::refresh()
{
    m_open.clear();
    m_title.clear();
    if (const Place *in = place(m_place))
        for (const Album &album : in->albums)
            if (album.folder == m_folder) {
                m_open = album.items;
                m_title = album.folder == "*"_L1 ? in->name : album.name;
            }
    if (m_oldestFirst)
        std::reverse(m_open.begin(), m_open.end());
    m_grid = rowsOf(m_open, columns, QLocale());
    m_heads.clear();
    m_months.clear();
    for (const Row &row : std::as_const(m_grid)) {
        m_heads << int(m_months.size());
        if (row.count == 0)
            m_months << QVariantMap{{u"label"_s, row.head}, {u"index"_s, row.first}};
    }
    Q_EMIT opened();
}

void Library::setOldestFirst(bool oldest)
{
    m_oldestFirst = oldest;
    m_settings.setValue("oldestFirst", oldest);
    refresh();
}

QString Library::keyOf(const Item &item)
{
    // Not the name itself: what is on a visitor's stick is not written down here.
    const QByteArray what = QFileInfo(item.path).fileName().toUtf8() + '/' + QByteArray::number(item.size);
    return u"turned/"_s + QString::fromLatin1(QCryptographicHash::hash(what, QCryptographicHash::Sha256).toHex().first(24));
}

QVariantMap Library::at(int index) const
{
    if (index < 0 || index >= m_open.size())
        return {};
    const Item &item = m_open[index];
    const QDateTime when = QDateTime::fromMSecsSinceEpoch(item.date);
    const QString name = QFileInfo(item.path).fileName(), day = QLocale().toString(when.date(), QLocale::LongFormat);
    return {{u"path"_s, item.path}, {u"name"_s, name}, {u"video"_s, item.video}, {u"title"_s, titleOf(name, day)},
        {u"when"_s, day}, {u"folder"_s, item.folder.section(u'/', -1)}, {u"turn"_s, m_settings.value(keyOf(item), 0)}};
}

QVariantMap Library::row(int row) const
{
    if (row < 0 || row >= m_grid.size())
        return {};
    const Row &one = m_grid[row];
    return {{u"head"_s, one.head}, {u"first"_s, one.first}, {u"count"_s, one.count}, {u"heads"_s, m_heads[row]}};
}

int Library::rowAt(qreal y, qreal head, qreal photos) const
{
    int low = 0, high = rows() - 1;
    while (low < high) {
        const int middle = (low + high + 1) / 2;
        if (m_heads[middle] * head + (middle - m_heads[middle]) * photos <= y)
            low = middle;
        else
            high = middle - 1;
    }
    return low;
}

int Library::rowOf(int index) const
{
    // The heading of a month starts at the same photo as the row under it, which comes later.
    const auto after = std::upper_bound(m_grid.begin(), m_grid.end(), index, [](int number, const Row &row) { return number < row.first; });
    return std::max(0, int(after - m_grid.begin()) - 1);
}

int Library::beside(int index, int by) const
{
    const int from = rowOf(index);
    int to = from + by;
    while (to >= 0 && to < m_grid.size() && m_grid[to].count == 0)
        to += by;
    if (to < 0 || to >= m_grid.size())
        return -1;
    return m_grid[to].first + std::min(index - m_grid[from].first, m_grid[to].count - 1);
}

int Library::indexOf(const QString &path) const
{
    for (int i = 0; i < m_open.size(); ++i)
        if (m_open[i].path == path)
            return i;
    return -1;
}

void Library::turn(int index)
{
    if (index < 0 || index >= m_open.size())
        return;
    const QString key = keyOf(m_open[index]);
    if (const int now = (m_settings.value(key, 0).toInt() + 1) % 4)
        m_settings.setValue(key, now);
    else
        m_settings.remove(key);
    Q_EMIT placesChanged();
}
