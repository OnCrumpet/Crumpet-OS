#include "library.h"
#include "../../files/src/names.h"
#include "../../files/src/network.h"
#include "covers.h"
#include "share.h"
#include <QCollator>
#include <QCryptographicHash>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QSaveFile>
#include <QStorageInfo>

using namespace Qt::StringLiterals;
using namespace songs;

static const QString device = u"device"_s;
static constexpr int most = 100'000, deepest = 12;

Library::Library(Covers *covers, const QString &data, const QString &cache, const QString &helper, Wall wall, QObject *parent)
    : QObject(parent), m_covers(covers), m_cache(cache), m_helper(helper), m_wall(std::move(wall)), m_settings(data + u"/radio.conf"_s, QSettings::IniFormat)
{
    QDir().mkpath(cache);
    m_order = m_settings.value("order", u"name"_s).toString();
    m_pool.setMaxThreadCount(3);
    // Being told about each file while an album is copied here, it would never be done.
    m_changed.setSingleShot(true);
    m_changed.setInterval(2000);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_changed, qOverload<>(&QTimer::start));
    connect(&m_changed, &QTimer::timeout, this, [this] { look(device); });
    // Nobody says so when a file only grows.
    m_growing.setSingleShot(true);
    m_growing.setInterval(10000);
    connect(&m_growing, &QTimer::timeout, this, [this] { look(device); });
    connect(&m_letGo, &QTimer::timeout, this, &Library::letGo);
    m_renew.setSingleShot(true);
    m_renew.setInterval(1000);
    connect(&m_settingsOfFiles, &QFileSystemWatcher::directoryChanged, &m_renew, qOverload<>(&QTimer::start));
    connect(&m_renew, &QTimer::timeout, this, &Library::renewNetwork);
}

Library::~Library() { leave(); }

void Library::open()
{
    if (std::exchange(m_opened, true) || m_left)
        return;
    Place here{.id = device, .name = tr("This device"), .sign = u"music"_s};
    for (const auto where : {QStandardPaths::MusicLocation, QStandardPaths::DownloadLocation}) {
        const QString folder = QStandardPaths::writableLocation(where);
        // Where the folder is not set up, the answer is the person's whole home.
        if (!folder.isEmpty() && folder != QDir::homePath() && !here.tops.contains(folder))
            here.tops << folder;
    }
    m_covers->setBase(device, QString());
    add(std::move(here));
    m_drives = std::make_unique<Drives>();
    connect(m_drives.get(), &Drives::changed, this, [this] { setDrives(m_drives->list()); });
    connect(m_drives.get(), &Drives::cannotOpen, this, [this](const QString &name) { Q_EMIT told(tr("%1 cannot be read").arg(name)); });
    // Its folder, as the file is replaced by a new one each time and may not be there yet.
    m_settingsOfFiles.addPath(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));
    renewNetwork();
}

void Library::renewNetwork()
{
    if (m_left)
        return;
    const QFileInfo file(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-files.conf"_s);
    const QString now = file.exists() ? QString::number(file.lastModified().toMSecsSinceEpoch()) + u'/' + QString::number(file.size()) : u"none"_s;
    if (now == m_filesStamp)
        return;
    m_filesStamp = now;
    // The old one may still be asking where a computer is. It is small, and stays until the app ends.
    if (Network *old = m_network.release())
        old->setParent(this);
    m_network = std::make_unique<Network>();
    sharesChanged();
    // One whose password was missing may open now.
    QStringList shut;
    for (const auto &one : m_places)
        if (one->share && !one->trouble.isEmpty() && !one->looking)
            shut << one->id;
    for (const QString &id : std::as_const(shut))
        look(id);
}

bool Library::leave()
{
    if (std::exchange(m_left, true))
        return true;
    for (const auto &place : m_places)
        *place->stop = true;
    m_covers->stop();
    const bool done = m_pool.waitForDone(2000) && m_covers->wait(2000);
    for (const auto &share : std::as_const(m_shares))
        if (share)
            share->retire();
    // KDE goes on opening a folder that was asked for, and would show it from then on.
    const auto waits = [this] { return std::any_of(m_shares.begin(), m_shares.end(), [](const auto &one) { return one && one->mounts(); }); };
    if (waits()) {
        QEventLoop loop;
        QTimer look;
        connect(&look, &QTimer::timeout, &loop, [&] { if (!waits()) loop.quit(); });
        look.start(50);
        QTimer::singleShot(10000, &loop, &QEventLoop::quit);
        loop.exec(QEventLoop::ExcludeUserInputEvents);
    }
    // More than once: what still reads there ends with this app.
    if (!m_mounted.isEmpty())
        QProcess::startDetached(u"/bin/sh"_s, {u"-c"_s, u"for i in 1 2 3; do fusermount3 -u \"$1\" && exit; sleep 1; done"_s, u"sh"_s, m_mounted});
    return done;
}

Library::Place *Library::place(const QString &id) const
{
    const auto found = std::find_if(m_places.begin(), m_places.end(), [&](const auto &one) { return one->id == id; });
    return found == m_places.end() ? nullptr : found->get();
}

QString Library::keptIn(const QString &place) const
{
    return m_cache + u'/' + QString::fromLatin1(QCryptographicHash::hash(place.toUtf8(), QCryptographicHash::Sha256).toHex().first(24)) + u".songs"_s;
}

bool Library::isOn(const QString &id) const { return !m_offNow.contains(id) && !m_settings.value("off").toStringList().contains(id); }

void Library::setPlace(const QString &id, bool on)
{
    Place *one = place(id);
    if (one && one->sign == "drive"_L1) {
        if (on)
            m_offNow.remove(id);
        else
            m_offNow << id;
    } else {
        QStringList off = m_settings.value("off").toStringList();
        off.removeAll(id);
        if (!on)
            off << id;
        m_settings.setValue("off", off);
        m_settings.sync();
    }
    if (one && !on) {
        *one->stop = true;
        one->looking = false;
        one->albums.clear();
        one->songs.clear();
        one->trouble.clear();
        QFile::remove(keptIn(id));
    } else if (one) {
        look(id);
    }
    gather();
    Q_EMIT placesChanged();
}

/// What was found in a place, so that it is there at once the next time. Of a stick nothing is kept.
static QByteArray packAll(const QString &place, const QList<Song> &all, const QList<Picture> &pictures)
{
    QJsonArray list, beside;
    for (const Song &song : all)
        list << pack(song);
    for (const Picture &one : pictures)
        beside << QJsonArray{one.path, one.size, one.date};
    return qCompress(QJsonDocument(QJsonObject{{u"form"_s, 1}, {u"place"_s, place}, {u"songs"_s, list}, {u"pictures"_s, beside}}).toJson(QJsonDocument::Compact));
}

static void unpackAll(const QString &place, const QByteArray &bytes, QList<Song> &all, QList<Picture> &pictures)
{
    // qUncompress believes the size that is written at the beginning.
    if (bytes.size() < 5 || quint8(bytes[0]) > 0x0f)
        return;
    const auto from = QJsonDocument::fromJson(qUncompress(bytes)).object();
    if (from[u"form"].toInt() != 1 || from[u"place"].toString() != place)
        return;
    for (const auto &one : from[u"songs"].toArray())
        if (const Song song = unpack(one.toObject()); song.path.startsWith(u'/'))
            all << song;
    for (const auto &one : from[u"pictures"].toArray())
        if (const QString path = one[0].toString(); path.startsWith(u'/'))
            pictures << Picture{path, path.section(u'/', 0, -2), one[1].toInteger(), one[2].toInteger()};
}

void Library::add(Place place)
{
    const QString id = place.id;
    if (place.sign != "drive"_L1 && isOn(id))
        if (QFile kept(keptIn(id)); kept.open(QIODevice::ReadOnly)) {
            QList<Picture> pictures;
            unpackAll(id, kept.readAll(), place.songs, pictures);
            place.albums = albumsOf(place.songs, pictures, place.tops);
        }
    m_places.push_back(std::make_unique<Place>(std::move(place)));
    look(id);
}

void Library::sharesChanged()
{
    const QVariantList folders = m_network->folders();
    QStringList kept{keptIn(device).section(u'/', -1)}, covers{device};
    for (const QVariant &one : folders) {
        covers << one.toMap()[u"path"_s].toString();
        kept << keptIn(covers.last()).section(u'/', -1);
    }
    const auto listed = [&](const QString &id) { return std::any_of(folders.begin(), folders.end(), [&](const QVariant &one) { return one.toMap()[u"path"_s].toString() == id; }); };
    QStringList away;
    std::erase_if(m_places, [&](const auto &one) {
        if (!one->share || listed(one->id))
            return false;
        *one->stop = true;
        one->share->retire();
        away << one->id;
        return true;
    });
    gather();
    // Taken off in Files, now or while this app was closed: nothing of it stays here, and nothing goes on
    // showing it to every program.
    for (const QString &file : QDir(m_cache).entryList({u"*.songs"_s}, QDir::Files))
        if (!kept.contains(file))
            QFile::remove(m_cache + u'/' + file);
    m_covers->keepOnly(covers);
    for (const QString &id : std::as_const(away))
        Q_EMIT gone(id);
    if (!away.isEmpty())
        m_letGo.start(1000);
    for (const QVariant &one : folders) {
        const QVariantMap folder = one.toMap();
        const QString path = folder[u"path"_s].toString();
        if (!place(path))
            add({.id = path, .name = tr("%1 on %2").arg(folder[u"name"_s].toString(), folder[u"about"_s].toString()), .sign = u"computer"_s, .tops = {QString()}, .share = newShare(path)});
    }
    gather();
    Q_EMIT placesChanged();
}

Share *Library::newShare(const QString &address)
{
    auto *share = new Share(m_network, address, this);
    connect(share, &Share::mounted, this, [this](const QString &base) { m_mounted = Share::topOf(base); });
    m_shares.removeAll(nullptr);
    m_shares << share;
    return share;
}

/// Ends showing the shared folders to every program, and tries until nothing in there is in use.
void Library::letGo()
{
    m_letGo.start(5000);
    // Between two songs nothing in there is open for a moment.
    if (m_left || m_inUse || std::any_of(m_shares.begin(), m_shares.end(), [](const auto &one) { return one && one->mounts(); }))
        return;
    if (m_mounted.isEmpty()) {
        m_letGo.stop();
        return;
    }
    auto *end = new QProcess(this);
    connect(end, &QProcess::errorOccurred, end, &QObject::deleteLater);
    connect(end, &QProcess::finished, this, [this, end, top = m_mounted](int code) {
        end->deleteLater();
        if (m_left || (code && (++m_tries < 3 || QStorageInfo(top).rootPath() == top)))
            return;
        m_tries = 0;
        m_letGo.stop();
        m_mounted.clear();
        // That was all of them. The others are opened again.
        QStringList others;
        for (const auto &one : m_places)
            if (one->share)
                others << one->id;
        for (const QString &id : std::as_const(others))
            look(id);
    });
    end->start(u"fusermount3"_s, {u"-u"_s, m_mounted});
}

void Library::setDrives(const QList<Drive> &drives)
{
    QStringList away;
    QString name;
    std::erase_if(m_places, [&](const auto &one) {
        if (one->sign != "drive"_L1 || std::any_of(drives.begin(), drives.end(), [&](const Drive &drive) { return drive.id == one->id && one->tops.contains(drive.path); }))
            return false;
        *one->stop = true;
        away << one->id;
        name = one->name;
        m_offNow.remove(one->id);
        return true;
    });
    gather(); // What it had is gone, and nothing may point there any more.
    for (const Drive &drive : drives)
        if (!place(drive.id)) {
            m_covers->setBase(drive.id, QString());
            add({.id = drive.id, .name = drive.name, .sign = u"drive"_s, .tops = {drive.path}});
        }
    gather();
    Q_EMIT placesChanged();
    for (const QString &id : std::as_const(away))
        Q_EMIT gone(id);
    if (!away.isEmpty())
        Q_EMIT told(tr("%1 was taken out").arg(name));
}

void Library::again()
{
    // Not the names: that would find those that come or go meanwhile, too.
    QStringList all;
    for (const auto &one : m_places)
        all << one->id;
    for (const QString &id : std::as_const(all))
        look(id);
}

void Library::look(const QString &id)
{
    Place *one = m_left ? nullptr : place(id);
    if (!one || !isOn(id))
        return;
    *one->stop = true;
    one->stop = std::make_shared<std::atomic_bool>(false);
    one->looking = true;
    Q_EMIT placesChanged();
    if (!one->share) {
        scanIt(id, QString());
        return;
    }
    one->share->open([this, id, stop = one->stop](const QString &base, const QString &trouble) {
        if (*stop) // First: at the end of the app the places are gone already.
            return;
        Place *one = place(id);
        if (!one || one->stop != stop)
            return;
        one->trouble = trouble;
        one->password = one->share->wantsPassword();
        if (base.isEmpty()) {
            one->looking = false;
            Q_EMIT placesChanged();
            return;
        }
        m_covers->setBase(id, base);
        ++m_fresh;
        Q_EMIT freshChanged();
        scanIt(id, base);
    });
}

Library::Found Library::scan(const QString &root, const QStringList &tops, const std::atomic_bool &stop)
{
    // What programs keep for themselves, such as the small pictures of a network drive.
    static const QStringList theirs{u"@eadir"_s, u"#recycle"_s, u"$recycle.bin"_s, u"lost+found"_s, u"system volume information"_s, u"#snapshot"_s, u"@recycle"_s, u"node_modules"_s};
    Found found;
    struct Folder { QString path; int depth; };
    QList<Folder> todo;
    for (const QString &top : tops)
        todo << Folder{top, 0};
    while (!todo.isEmpty() && found.songs.size() < most) {
        const Folder folder = todo.takeFirst();
        const QString here = root + folder.path;
        // A folder that went away meanwhile is no failure, a drive that stopped answering is one.
        if (const QFileInfo is(here); !is.isDir() || !is.isReadable()) {
            if (folder.depth == 0 && !root.isEmpty())
                found.whole = false;
            continue;
        }
        found.folders << folder.path;
        QList<Picture> pictures;
        bool any = false;
        QDirIterator all(here, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks | QDir::Readable);
        while (all.hasNext()) {
            if (stop) {
                found.whole = false;
                return found;
            }
            const QFileInfo file = all.nextFileInfo();
            const QString name = file.fileName(), path = folder.path + u'/' + name;
            if (file.isDir()) {
                if (folder.depth < deepest && !name.startsWith(u'.') && !theirs.contains(name.toLower()))
                    todo << Folder{path, folder.depth + 1};
                continue;
            }
            const qint64 date = file.lastModified().toMSecsSinceEpoch();
            if (isSong(name) && file.size() > 4000) {
                any = true;
                found.young |= qAbs(QDateTime::currentMSecsSinceEpoch() - date) < 20'000;
                found.songs << Song{.path = path, .folder = folder.path, .size = file.size(), .date = date};
            } else if (coverRank(name)) {
                pictures << Picture{path, folder.path, file.size(), date};
            }
        }
        // A folder of photos has no covers. That of an album on two discs has one, and songs only below it.
        if (!any)
            pictures.removeIf([](const Picture &one) { return coverRank(one.path.section(u'/', -1)) < 90; });
        found.pictures << pictures;
    }
    // What a drive gives after it stopped answering looks like empty folders.
    for (const QString &top : tops)
        if (!root.isEmpty() && !QFileInfo(root + top).isDir())
            found.whole = false;
    return found;
}

void Library::askAbout(const QString &base, const QStringList &tops, QList<Song> &all, const std::atomic_bool &stop, const std::function<void()> &sofar) const
{
    QElapsedTimer since;
    since.start();
    qint64 wait = 1500;
    qsizetype next = 0;
    const auto unknown = [&] {
        while (next < all.size() && all[next].known)
            ++next;
        return next < all.size();
    };
    // Each start of the helper is behind a wall that shows only this folder.
    for (const QString &top : tops) {
        const QString folder = base + top;
        next = 0;
        for (int broke = 0; broke < 100 && unknown() && !stop;) {
            QProcess helper;
            helper.setStandardErrorFile(QProcess::nullDevice());
            QStringList line = m_wall(folder);
            line << m_helper;
            const QString program = line.takeFirst();
            helper.start(program, line);
            if (!helper.waitForStarted(5000)) {
                qWarning() << "Songs cannot be looked into:" << helper.errorString();
                return;
            }
            while (unknown() && !stop) {
                Song &song = all[next];
                if (!(base + song.path).startsWith(folder + u'/')) {
                    ++next;
                    continue;
                }
                helper.write(QJsonDocument(QJsonArray{base + song.path}).toJson(QJsonDocument::Compact) + '\n');
                QElapsedTimer asked;
                asked.start();
                while (!helper.canReadLine() && helper.state() == QProcess::Running && !stop && asked.elapsed() < 20000)
                    helper.waitForReadyRead(200);
                if (stop)
                    break;
                const bool answered = helper.canReadLine();
                if (answered) {
                    QJsonObject said = QJsonDocument::fromJson(helper.readLine()).object();
                    said[u"path"_s] = song.path;
                    said[u"size"_s] = song.size;
                    said[u"date"_s] = song.date;
                    song = unpack(said);
                }
                // One that broke the helper, or that it never came back from, is shown by its name.
                song.known = true;
                if (since.elapsed() > wait) {
                    sofar();
                    wait = since.elapsed() * 2; // Making albums of all of them takes longer each time.
                }
                if (!answered) {
                    ++broke;
                    break;
                }
            }
            helper.closeWriteChannel();
            if (!helper.waitForFinished(stop ? 0 : 1000)) {
                helper.kill();
                helper.waitForFinished(1000);
            }
        }
    }
}

void Library::scanIt(const QString &id, const QString &base)
{
    const Place *one = place(id);
    m_pool.start([this, id, base, tops = one->tops, known = one->songs, first = one->albums.isEmpty(), stop = one->stop, share = one->share != nullptr, stick = one->sign == "drive"_L1, kept = keptIn(id)] {
        Found all = scan(base, tops, *stop);
        if (*stop)
            return;
        if (share && !all.whole) {
            QMetaObject::invokeMethod(this, [this, id, stop] {
                Place *one = *stop ? nullptr : place(id);
                if (!one || one->stop != stop)
                    return;
                one->looking = false;
                one->trouble = names::tr("%1 does not answer. Is it switched on, and on the same network?").arg(names::of(u"smb://"_s + QUrl(id).host()));
                Q_EMIT placesChanged();
            });
            return;
        }
        QHash<QString, const Song *> before;
        for (const Song &song : known)
            before.insert(song.path, &song);
        for (Song &song : all.songs)
            if (const Song *old = before.value(song.path); old && old->known && old->size == song.size && old->date == song.date)
                song = *old;
        const auto tell = [&](bool last) {
            QMetaObject::invokeMethod(this, [this, id, base, stop, songs = all.songs, albums = albumsOf(all.songs, all.pictures, tops), folders = all.folders, young = all.young, last] {
                Place *in = *stop ? nullptr : place(id);
                if (!in || in->stop != stop)
                    return;
                in->looking = !last;
                in->base = base;
                in->songs = songs;
                in->albums = albums;
                if (id == device && last && young)
                    m_growing.start();
                // The system allows only so many.
                if (id == device && last && folders.size() < 2000)
                    for (const QString &folder : folders)
                        if (!m_watcher.directories().contains(folder))
                            m_watcher.addPath(folder);
                gather();
                Q_EMIT placesChanged();
            });
        };
        // By their names at once, and by what they say about themselves as that comes. With something on
        // the screen already, that stays until all is known.
        if (first && !all.songs.isEmpty())
            tell(false);
        askAbout(base, tops, all.songs, *stop, [&] { if (first) tell(false); });
        if (*stop)
            return;
        if (!stick)
            if (QSaveFile file(kept); file.open(QIODevice::WriteOnly)) {
                file.write(packAll(id, all.songs, all.pictures));
                file.commit();
                QMetaObject::invokeMethod(this, [this, id, kept] {
                    if (!m_left && (!place(id) || !isOn(id))) // Taken off meanwhile.
                        QFile::remove(kept);
                });
            }
        tell(true);
    });
}

QVariantList Library::places() const
{
    QVariantList list;
    for (const auto &one : m_places)
        list << QVariantMap{{u"id"_s, one->id}, {u"name"_s, one->name}, {u"sign"_s, one->sign}, {u"on"_s, isOn(one->id)}, {u"looking"_s, one->looking},
            {u"trouble"_s, one->trouble}, {u"password"_s, one->password}, {u"count"_s, one->songs.size()}};
    return list;
}

bool Library::looking() const { return std::any_of(m_places.begin(), m_places.end(), [](const auto &one) { return one->looking; }); }

void Library::setOrder(const QString &order) { m_order = order; m_settings.setValue("order", order); gather(); }
void Library::setSearch(const QString &search) { m_search = search; gather(); }

static QString nameOf(const Album &album) { return album.loose ? Library::tr("Single songs") : album.name; }

void Library::gather()
{
    m_all.clear();
    m_shown.clear();
    for (const auto &one : m_places)
        for (const Album &album : std::as_const(one->albums)) {
            m_all << Known{&album, one.get()};
            QStringList in{nameOf(album), album.by};
            if (!m_search.isEmpty())
                for (const Song &song : album.songs)
                    in << song.title << song.artist;
            if (finds(m_search, in))
                m_shown << m_all.last();
        }
    QCollator names;
    names.setNumericMode(true);
    names.setCaseSensitivity(Qt::CaseInsensitive);
    names.setIgnorePunctuation(true);
    std::stable_sort(m_shown.begin(), m_shown.end(), [&](const Known &a, const Known &b) {
        if (a.album->loose != b.album->loose)
            return b.album->loose; // Those last.
        if (m_order == "added"_L1 && a.album->date != b.album->date)
            return a.album->date > b.album->date;
        if (m_order == "by"_L1) {
            // Those that are by nobody known stand last.
            if (a.album->by.isEmpty() != b.album->by.isEmpty())
                return b.album->by.isEmpty();
            if (const int by = names.compare(a.album->by, b.album->by))
                return by < 0;
            if (a.album->year != b.album->year)
                return a.album->year < b.album->year;
        }
        return names.compare(a.album->name, b.album->name) < 0;
    });
    Q_EMIT changed();
}

QString Library::coverOf(const Known &known) const
{
    const Album &album = *known.album;
    const bool keep = known.place->sign != "drive"_L1;
    if (!album.cover.isEmpty())
        return coverName(known.place->id, album.cover, false, keep, album.coverStamp);
    if (album.inside < 0)
        return {};
    const Song &song = album.songs[album.inside];
    return coverName(known.place->id, song.path, true, keep, QString::number(song.size) + u'/' + QString::number(song.date));
}

static QString idOf(const Album &album, const QString &place) { return place + u'\n' + album.id; }

QVariantMap Library::about(const Known &known) const
{
    const Album &album = *known.album;
    return {{u"id"_s, idOf(album, known.place->id)}, {u"name"_s, nameOf(album)}, {u"by"_s, album.by}, {u"year"_s, album.year ? QString::number(album.year) : QString()}, {u"cover"_s, coverOf(known)}};
}

QVariantMap Library::at(int index) const { return index < 0 || index >= m_shown.size() ? QVariantMap() : about(m_shown[index]); }

Library::Known Library::find(const QString &id) const
{
    for (const Known &one : m_all)
        if (id.endsWith(one.album->id) && id == idOf(*one.album, one.place->id))
            return one;
    return {nullptr, nullptr};
}

int Library::indexOf(const QString &id) const
{
    for (int i = 0; i < m_shown.size(); ++i)
        if (id.endsWith(m_shown[i].album->id) && id == idOf(*m_shown[i].album, m_shown[i].place->id))
            return i;
    return -1;
}

QVariantMap Library::album(const QString &id) const
{
    const Known known = find(id);
    if (!known.album)
        return {};
    QVariantMap out = about(known);
    QVariantList list;
    int length = 0;
    for (const Song &song : known.album->songs) {
        length += song.length;
        list << QVariantMap{{u"title"_s, song.title}, {u"by"_s, song.artist == known.album->by ? QString() : song.artist}, {u"length"_s, song.length}, {u"number"_s, song.number}, {u"id"_s, QString(known.place->id + u'\n' + song.path)}};
    }
    out[u"place"_s] = known.place->name;
    out[u"length"_s] = length;
    out[u"songs"_s] = list;
    return out;
}

QList<Library::Piece> Library::pieces(const QString &id) const
{
    QList<Known> some = m_shown;
    if (!id.isEmpty()) {
        const Known known = find(id);
        some = known.album ? QList<Known>{known} : QList<Known>();
    }
    QList<Piece> all;
    for (const Known &one : std::as_const(some)) {
        const QString cover = coverOf(one);
        for (const Song &song : one.album->songs)
            all << pieceOf(one, song, cover);
    }
    return all;
}

Library::Piece Library::pieceOf(const Known &known, const Song &song, const QString &cover)
{
    return {idOf(*known.album, known.place->id), nameOf(*known.album), song.title, song.artist.isEmpty() ? known.album->by : song.artist, cover, song.path, known.place->id, song.length};
}

QString Library::keyOf(const QString &id)
{
    const QString place = id.section(u'\n', 0, 0), path = id.section(u'\n', 1);
    return place.startsWith("smb://"_L1) ? place + path : path;
}

QHash<QString, Library::Piece> Library::find(const QSet<QString> &keys) const
{
    QHash<QString, Piece> found;
    if (keys.isEmpty())
        return found;
    for (const Known &one : m_all)
        for (const Song &song : one.album->songs)
            if (const QString key = keyOf(QString(one.place->id + u'\n' + song.path)); keys.contains(key) && !found.contains(key))
                found[key] = pieceOf(one, song, coverOf(one));
    return found;
}

void Library::reach(const QStringList &places, std::function<void(const QHash<QString, QString> &, const QStringList &, const QString &)> done)
{
    struct Wait { QHash<QString, QString> bases; QStringList folders; QString trouble; int left = 1; };
    auto wait = std::make_shared<Wait>();
    const auto one = [wait, done = std::move(done)] {
        if (!--wait->left)
            done(wait->bases, wait->folders, wait->trouble);
    };
    for (const QString &id : places) {
        const Place *is = place(id);
        if (!is)
            continue;
        if (!is->share) {
            wait->bases[id] = QString();
            wait->folders << is->tops;
            continue;
        }
        ++wait->left;
        is->share->open([this, wait, one, id](const QString &base, const QString &trouble) {
            if (m_left)
                return;
            if (base.isEmpty()) {
                wait->trouble = trouble;
            } else {
                m_covers->setBase(id, base);
                wait->bases[id] = base;
                wait->folders << base;
            }
            one();
        });
    }
    one();
}
