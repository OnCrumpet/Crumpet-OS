#include "library.h"
#include "../../files/src/names.h"
#include "../../files/src/network.h"
#include "covers.h"
#include "share.h"
#include <QCollator>
#include <QCryptographicHash>
#include <QEventLoop>
#include <QLocale>
#include <QProcess>
#include <QSaveFile>
#include <QStorageInfo>

using namespace Qt::StringLiterals;
using namespace shelf;

static const QString device = u"device"_s;

Library::Library(Covers *covers, const QString &data, const QString &cache, QObject *parent)
    : QObject(parent), m_covers(covers), m_cache(cache), m_seen(data + u"/seen.conf"_s), m_settings(data + u"/films.conf"_s, QSettings::IniFormat)
{
    QDir().mkpath(cache);
    m_kind = m_settings.value("kind", u"all"_s).toString();
    m_order = m_settings.value("order", u"name"_s).toString();
    m_pool.setMaxThreadCount(3);
    m_changed.setSingleShot(true);
    m_changed.setInterval(2000);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_changed, qOverload<>(&QTimer::start));
    connect(&m_changed, &QTimer::timeout, this, [this] { look(device); });
    // Nobody says so when a file only grows, as one does that is being copied here.
    m_growing.setSingleShot(true);
    m_growing.setInterval(10000);
    connect(&m_growing, &QTimer::timeout, this, [this] { look(device); });

    Place here{.id = device, .name = tr("This device"), .sign = u"film"_s};
    for (const auto where : {QStandardPaths::MoviesLocation, QStandardPaths::DownloadLocation}) {
        const QString folder = QStandardPaths::writableLocation(where);
        // Where the folder is not set up, the answer is the person's whole home.
        if (!folder.isEmpty() && folder != QDir::homePath() && !here.tops.contains(folder))
            here.tops << folder;
    }
    connect(&m_letGo, &QTimer::timeout, this, &Library::letGo);
    m_covers->setBase(device, QString());
    add(std::move(here));
    connect(&m_drives, &Drives::changed, this, [this] { setDrives(m_drives.list()); });
    connect(&m_drives, &Drives::cannotOpen, this, [this](const QString &name) { Q_EMIT told(tr("%1 cannot be read").arg(name)); });
    // Its folder, as the file is replaced by a new one each time and may not be there yet.
    m_settingsOfFiles.addPath(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));
    m_renew.setSingleShot(true);
    m_renew.setInterval(1000);
    connect(&m_settingsOfFiles, &QFileSystemWatcher::directoryChanged, &m_renew, qOverload<>(&QTimer::start));
    connect(&m_renew, &QTimer::timeout, this, &Library::renewNetwork);
    renewNetwork();
}

Library::~Library() { leave(); }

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

Library::Place *Library::place(const QString &id)
{
    const auto found = std::find_if(m_places.begin(), m_places.end(), [&](const auto &one) { return one->id == id; });
    return found == m_places.end() ? nullptr : found->get();
}

QString Library::keptIn(const QString &place) const
{
    return m_cache + u'/' + QString::fromLatin1(QCryptographicHash::hash(place.toUtf8(), QCryptographicHash::Sha256).toHex().first(24)) + u".found"_s;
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
        one->titles.clear();
        one->files.clear();
        one->trouble.clear();
        QFile::remove(keptIn(id));
    } else if (one) {
        look(id);
    }
    gather();
    Q_EMIT placesChanged();
}

void Library::add(Place place)
{
    const QString id = place.id;
    if (place.share && isOn(id))
        if (QFile kept(keptIn(id)); kept.open(QIODevice::ReadOnly)) {
            place.files = scan::unpack(id, kept.readAll());
            place.titles = titlesOf(place.files);
        }
    m_places.push_back(std::make_unique<Place>(std::move(place)));
    look(id);
}

void Library::sharesChanged()
{
    const QVariantList folders = m_network->folders();
    QStringList kept, covers{device};
    for (const QVariant &one : folders) {
        covers << one.toMap()[u"path"_s].toString();
        kept << keptIn(covers.last()).section(u'/', -1);
    }
    const auto listed = [&](const QString &id) { return std::any_of(folders.begin(), folders.end(), [&](const QVariant &one) { return one.toMap()[u"path"_s].toString() == id; }); };
    const auto before = m_places.size();
    std::erase_if(m_places, [&](const auto &one) {
        if (!one->share || listed(one->id))
            return false;
        *one->stop = true;
        one->share->retire();
        return true;
    });
    gather();
    // Taken off in Files, now or while this app was closed: nothing of it stays here, and nothing goes on
    // showing it to every program.
    for (const QString &file : QDir(m_cache).entryList({u"*.found"_s}, QDir::Files))
        if (!kept.contains(file))
            QFile::remove(m_cache + u'/' + file);
    m_covers->keepOnly(covers);
    if (m_places.size() < before)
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

void Library::letGo()
{
    m_letGo.start(5000);
    // One that was taken off can still be on its way, and a film that starts has not opened its file yet.
    if (m_left || m_plays.running || std::any_of(m_shares.begin(), m_shares.end(), [](const auto &one) { return one && one->mounts(); }))
        return;
    if (m_mounted.isEmpty()) {
        m_letGo.stop();
        return;
    }
    auto *end = new QProcess(this);
    connect(end, &QProcess::errorOccurred, end, &QObject::deleteLater);
    connect(end, &QProcess::finished, this, [this, end, top = m_mounted](int code) {
        end->deleteLater();
        if (m_left)
            return;
        // No: a film plays from there, or a cover is being made. Or somebody else ended it already.
        if (code && (++m_tries < 3 || QStorageInfo(top).rootPath() == top))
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
    QString gone;
    std::erase_if(m_places, [&](const auto &one) {
        if (one->sign != "drive"_L1 || std::any_of(drives.begin(), drives.end(), [&](const Drive &drive) { return drive.id == one->id && one->tops.contains(drive.path); }))
            return false;
        *one->stop = true;
        gone = one->name;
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
    if (!gone.isEmpty())
        Q_EMIT told(tr("%1 was taken out").arg(gone));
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
    if (m_left)
        return;
    Place *one = place(id);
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

void Library::scanIt(const QString &id, const QString &base)
{
    const Place *one = place(id);
    m_pool.start([this, id, base, tops = one->tops, known = one->files, first = one->titles.isEmpty(), stop = one->stop, share = one->share != nullptr, kept = keptIn(id)] {
        const auto tell = [&](const scan::Found &now, bool last) {
            const QList<Title> titles = titlesOf(now.files);
            QMetaObject::invokeMethod(this, [this, id, stop, files = share ? now.files : QList<File>(), titles, folders = now.folders, young = now.young, last] { found(id, stop, files, titles, folders, young, last); });
        };
        // With something on the screen already, that stays until all is found.
        const scan::Found all = scan::look(base, tops, known, *stop, first ? [&](const scan::Found &now) { tell(now, false); } : std::function<void(const scan::Found &)>());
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
        if (share)
            if (QSaveFile file(kept); file.open(QIODevice::WriteOnly)) {
                file.write(scan::pack(id, all.files));
                file.commit();
                QMetaObject::invokeMethod(this, [this, id, kept] {
                    if (!m_left && (!place(id) || !isOn(id))) // Taken off meanwhile.
                        QFile::remove(kept);
                });
            }
        tell(all, true);
    });
}

void Library::found(const QString &id, const std::shared_ptr<std::atomic_bool> &stop, const QList<File> &files, const QList<Title> &titles, const QStringList &folders, bool young, bool last)
{
    Place *in = *stop ? nullptr : place(id);
    if (!in || in->stop != stop)
        return;
    in->looking = !last;
    in->files = files;
    in->titles = titles;
    if (id == device && last && young)
        m_growing.start();
    // The system allows only so many.
    if (id == device && last && folders.size() < 2000)
        for (const QString &folder : folders)
            if (!m_watcher.directories().contains(folder))
                m_watcher.addPath(folder);
    gather();
    Q_EMIT placesChanged();
}

QVariantList Library::places() const
{
    QVariantList list;
    for (const auto &one : m_places)
        list << QVariantMap{{u"id"_s, one->id}, {u"name"_s, one->name}, {u"sign"_s, one->sign}, {u"on"_s, isOn(one->id)}, {u"looking"_s, one->looking},
            {u"trouble"_s, one->trouble}, {u"password"_s, one->password}, {u"count"_s, one->titles.size()}};
    return list;
}

bool Library::looking() const
{
    return std::any_of(m_places.begin(), m_places.end(), [](const auto &one) { return one->looking; });
}

bool Library::both() const
{
    const auto isSeries = [](const Known &one) { return one.title->series; };
    return std::any_of(m_all.begin(), m_all.end(), isSeries) && !std::all_of(m_all.begin(), m_all.end(), isSeries);
}

void Library::setKind(const QString &kind) { m_kind = kind; m_settings.setValue("kind", kind); gather(); }
void Library::setOrder(const QString &order) { m_order = order; m_settings.setValue("order", order); gather(); }
void Library::setSearch(const QString &search) { m_search = search; gather(); }

int Library::nextOf(const Title &title) const
{
    // After the one that was seen last, or that one itself if it was left in the middle.
    int last = -1;
    qint64 when = 0;
    for (int i = 0; i < title.pieces.size(); ++i)
        if (const auto how = m_seen.of(title.pieces[i].key); how.when > when) {
            last = i;
            when = how.when;
        }
    if (last < 0)
        return 0;
    if (!title.series || !m_seen.of(title.pieces[last].key).whole)
        return last;
    for (int i = last + 1; i < title.pieces.size(); ++i)
        if (!m_seen.of(title.pieces[i].key).whole)
            return i;
    return last;
}

void Library::gather()
{
    m_all.clear();
    m_shown.clear();
    m_going.clear();
    struct Going { Known known; qint64 when; };
    QList<Going> going;
    for (const auto &one : m_places)
        for (const Title &title : std::as_const(one->titles)) {
            const Known known{&title, one.get()};
            m_all << known;
            const auto how = m_seen.of(title.pieces[nextOf(title)].key);
            qint64 when = 0;
            for (const Piece &piece : title.pieces)
                when = qMax(when, m_seen.of(piece.key).when);
            if (when && !how.whole)
                going << Going{known, when};
            if ((m_kind == "films"_L1 && title.series) || (m_kind == "series"_L1 && !title.series) || (m_kind == "new"_L1 && how.whole) || !finds(m_search, title.name))
                continue;
            m_shown << known;
        }
    QCollator names;
    names.setNumericMode(true);
    names.setCaseSensitivity(Qt::CaseInsensitive);
    names.setIgnorePunctuation(true);
    std::stable_sort(m_shown.begin(), m_shown.end(), [&](const Known &a, const Known &b) {
        if (m_order == "added"_L1 && a.title->date != b.title->date)
            return a.title->date > b.title->date;
        if (m_order == "year"_L1 && a.title->year != b.title->year)
            return a.title->year > b.title->year;
        if (const int by = names.compare(a.title->sort, b.title->sort))
            return by < 0;
        return a.title->year < b.title->year;
    });
    std::stable_sort(going.begin(), going.end(), [](const Going &a, const Going &b) { return a.when > b.when; });
    for (const Going &one : std::as_const(going).first(qMin(going.size(), 12)))
        m_going << about(one.known);
    Q_EMIT changed();
}

QVariantMap Library::picture(const Known &known, const QString &beside, const QString &besideStamp, const Piece &piece) const
{
    const bool film = beside.isEmpty(), keep = known.place->sign != "drive"_L1;
    const QString stamp = !film ? besideStamp : QString::number(piece.size) + u'/' + QString::number(piece.date);
    return {{u"picture"_s, coverOf(known.place->id, film ? piece.files.first() : beside, film, keep, stamp)}, {u"film"_s, film}};
}

/// "S2 E5", as people write it everywhere, also between Arabic words.
static QString numberOf(const Piece &piece) { return u"S%1 E%2"_s.arg(piece.season).arg(piece.episode); }

QVariantMap Library::about(const Known &known) const
{
    const Title &title = *known.title;
    const Piece &next = title.pieces[nextOf(title)];
    const auto how = m_seen.of(next.key);
    QVariantMap out{{u"id"_s, QString(known.place->id + u'\n' + title.id)}, {u"name"_s, title.name}, {u"year"_s, title.year ? QString::number(title.year) : QString()}, {u"series"_s, title.series},
        {u"share"_s, how.whole ? 0 : how.share()}, {u"whole"_s, how.whole}, {u"about"_s, title.series ? numberOf(next) : title.year ? QString::number(title.year) : QString()}};
    out.insert(picture(known, title.picture, title.pictureStamp, title.pieces.first()));
    return out;
}

QVariantMap Library::at(int index) const { return index < 0 || index >= m_shown.size() ? QVariantMap() : about(m_shown[index]); }

Library::Known Library::find(const QString &id) const
{
    for (const Known &one : m_all)
        if (id.endsWith(one.title->id) && id == one.place->id + u'\n' + one.title->id)
            return one;
    return {nullptr, nullptr};
}

int Library::indexOf(const QString &id) const
{
    for (int i = 0; i < m_shown.size(); ++i)
        if (id.endsWith(m_shown[i].title->id) && id == m_shown[i].place->id + u'\n' + m_shown[i].title->id)
            return i;
    return -1;
}

static QString clock(qint64 time)
{
    const qint64 minutes = time / 60000;
    return minutes >= 60 ? u"%1:%2"_s.arg(minutes / 60).arg(minutes % 60, 2, 10, u'0') + u":%1"_s.arg(time / 1000 % 60, 2, 10, u'0') : u"%1:%2"_s.arg(minutes).arg(time / 1000 % 60, 2, 10, u'0');
}

QVariantMap Library::title(const QString &id) const
{
    const Known known = find(id);
    if (!known.title)
        return {};
    const Title &title = *known.title;
    QVariantMap out = about(known);
    out[u"plot"_s] = title.plot;
    out[u"place"_s] = known.place->name;
    out[u"next"_s] = nextOf(title);
    QVariantList pieces;
    int season = -1;
    for (const Piece &piece : title.pieces) {
        const auto how = m_seen.of(piece.key);
        const QString name = !piece.name.isEmpty() ? piece.name : title.series ? tr("Episode %1").arg(QLocale().toString(piece.episode)) : QFileInfo(piece.files.first()).completeBaseName();
        QVariantMap one{{u"name"_s, name}, {u"number"_s, title.series ? numberOf(piece) : QString()}, {u"head"_s, !title.series || piece.season == season ? QString() : piece.season ? tr("Season %1").arg(QLocale().toString(piece.season)) : tr("Specials")},
            {u"share"_s, how.whole ? 0 : how.share()}, {u"whole"_s, how.whole}, {u"at"_s, how.whole || (!how.place && !how.part) ? QString() : clock(how.place)}, {u"size"_s, QLocale().formattedDataSize(piece.size, 1, QLocale::DataSizeSIFormat)}};
        one.insert(picture(known, piece.picture, piece.pictureStamp, piece));
        season = piece.season;
        pieces << one;
    }
    out[u"pieces"_s] = pieces;
    return out;
}

void Library::setSeen(const QString &id, int piece, bool seen)
{
    const Known known = find(id);
    if (!known.title)
        return;
    for (int i = 0; i < known.title->pieces.size(); ++i)
        if (piece < 0 || piece == i)
            m_seen.setWhole(known.title->pieces[i].key, seen);
    gather();
}

void Library::play(const QString &id, int piece, bool beginning)
{
    const Known known = find(id);
    if ((m_plays.running && m_plays.started) || !known.title || piece < 0 || piece >= known.title->pieces.size())
        return;
    const Piece &one = known.title->pieces[piece];
    const auto how = m_seen.of(one.key);
    const bool goesOn = !beginning && !how.whole && how.part < one.files.size();
    m_plays = {id, piece, goesOn ? how.part : 0, one.key, one.files, 0, true, false, m_plays.turn};
    // A few seconds before, to find one's way back into it.
    playPart(goesOn ? qMax(0LL, how.place - 5000) : 0);
}

void Library::giveUp()
{
    if (!m_plays.started)
        m_plays.running = false;
}

void Library::playPart(qint64 from)
{
    m_plays.started = false;
    const int turn = ++m_plays.turn; // Another film can be asked for while this one waits.
    const Known known = find(m_plays.id);
    const auto fail = [this](const QString &why) {
        m_plays.running = false;
        Q_EMIT told(why);
        Q_EMIT back(m_plays.id, m_plays.piece);
    };
    if (!known.title) {
        fail(tr("It is not there any more."));
        return;
    }
    const QString name = known.title->series ? known.title->name + u" · "_s + numberOf(known.title->pieces[m_plays.piece]) : known.title->name;
    // Which episodes there are to go to. A film has none, and "next" does not end it.
    const bool next = known.title->series && m_plays.piece + 1 < known.title->pieces.size(), previous = known.title->series && m_plays.piece > 0;
    const QString around = next && previous ? u"both"_s : next ? u"next"_s : previous ? u"previous"_s : u"none"_s;
    const auto go = [this, turn, from, fail, name, around, share = known.place->share != nullptr](const QString &base, const QString &trouble) {
        if (m_left || !m_plays.running || m_plays.turn != turn)
            return;
        if (!trouble.isEmpty() || (share && base.isEmpty())) {
            fail(trouble);
            return;
        }
        const QString path = base + m_plays.files[m_plays.part];
        if (!share && !QFileInfo::exists(path)) {
            fail(tr("It is not there any more."));
            return;
        }
        m_plays.started = true;
        Q_EMIT start(path, name, from, around);
    };
    Q_EMIT opening(name);
    if (known.place->share)
        known.place->share->open([this, go, id = known.place->id](const QString &base, const QString &trouble) {
            if (!base.isEmpty() && !m_left)
                m_covers->setBase(id, base);
            go(base, trouble);
        });
    else
        go({}, {});
}

void Library::reached(qint64 place, qint64 duration)
{
    if (!m_plays.running)
        return;
    m_plays.place = place;
    m_seen.reached(m_plays.key, m_plays.part, int(m_plays.files.size()), place, duration);
}

void Library::ended(const QString &how)
{
    if (!m_plays.running)
        return;
    const bool last = m_plays.part + 1 >= m_plays.files.size();
    if (how == "end"_L1 && !last) {
        ++m_plays.part;
        playPart(0);
        return;
    }
    m_plays.running = false;
    if (how == "end"_L1)
        m_seen.setWhole(m_plays.key, true);
    gather();
    const Known known = find(m_plays.id);
    int piece = m_plays.piece;
    if (known.title && known.title->series) {
        if (how == "next"_L1 && piece + 1 < known.title->pieces.size()) {
            play(m_plays.id, piece + 1, false);
            return;
        }
        if (how == "previous"_L1 && piece > 0) {
            play(m_plays.id, piece - 1, false);
            return;
        }
        if (how == "end"_L1)
            piece = nextOf(*known.title);
    }
    if (how == "failed"_L1)
        sayWhy(known);
    Q_EMIT back(m_plays.id, piece);
}

/// Is it the film, or was the stick pulled out or the network lost?
void Library::sayWhy(const Known &known)
{
    const QString gone = tr("It is not there any more."), broken = tr("This film cannot be played here.");
    if (!known.title)
        Q_EMIT told(gone);
    else if (!known.place->share)
        Q_EMIT told(QFileInfo::exists(m_plays.files[m_plays.part]) ? broken : gone);
    else
        known.place->share->open([this, broken](const QString &, const QString &trouble) {
            if (!m_left && !m_plays.running)
                Q_EMIT told(trouble.isEmpty() ? broken : trouble);
        });
}
