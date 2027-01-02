#include "playlists.h"
#include <QCollator>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

using namespace Qt::StringLiterals;

// What a person puts together is far below this. A file above it is not shown, and so never cut short either.
static constexpr qint64 largest = 4'000'000;
static constexpr int most = 10'000;
static constexpr auto ending = ".m3u8"_L1;

Playlists::Playlists(Library *library, const QString &folder, QObject *parent) : QObject(parent), m_folder(QDir::cleanPath(folder)), m_library(library)
{
    m_changed.setSingleShot(true);
    m_changed.setInterval(300);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_changed, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_changed, qOverload<>(&QTimer::start));
    connect(&m_changed, &QTimer::timeout, this, &Playlists::look);
    connect(library, &Library::changed, this, [this] { findSongs(); Q_EMIT changed(); });
    look();
}

QString Playlists::folderIn(const QString &music, const QString &data)
{
    // Where the folder for music is not set up, the answer is the person's whole home.
    const bool is = !music.isEmpty() && QDir::cleanPath(music) != QDir::cleanPath(QDir::homePath());
    return (is ? music : data) + u"/Playlists"_s;
}

Playlists::Sheet Playlists::read(const QByteArray &text)
{
    Sheet sheet;
    QStringList above;
    // Older programs write Latin-1 or UTF-16. What is not understood would be lost when the list is written again.
    // Each line is looked at alone, as another program may have added one to a list in UTF-8.
    QByteArray all = text;
    if (const auto marked = QStringConverter::encodingForData(text); marked && *marked != QStringConverter::Utf8)
        all = QString(QStringDecoder(*marked)(text)).toUtf8();
    for (const QByteArray &one : all.split('\n')) {
        QString line = QUtf8StringView(one).isValidUtf8() ? QString::fromUtf8(one) : QString::fromLatin1(one);
        if (line.endsWith(u'\r'))
            line.chop(1);
        if (line.startsWith(QChar(0xfeff)))
            line.remove(0, 1);
        if (line.isEmpty() || (above.isEmpty() && sheet.items.isEmpty() && line.trimmed() == "#EXTM3U"_L1))
            continue;
        above << line;
        if (!line.startsWith(u'#')) {
            above.removeLast();
            if (sheet.items.isEmpty()) {
                // What a song is told about begins with this. Before it, it is about the list.
                const auto about = std::find_if(above.begin(), above.end(), [](const QString &one) { return one.startsWith("#EXTINF:"_L1); });
                sheet.top = QStringList(above.begin(), about);
                above.erase(above.begin(), about);
            }
            sheet.items << Item{std::exchange(above, {}), line};
        }
    }
    (sheet.items.isEmpty() ? sheet.top : sheet.below) = above;
    return sheet;
}

QByteArray Playlists::write(const Sheet &sheet)
{
    QStringList lines{u"#EXTM3U"_s};
    lines << sheet.top;
    for (const Item &one : sheet.items)
        lines << one.above << one.line;
    return (lines + sheet.below).join(u'\n').toUtf8() + '\n';
}

void Playlists::look()
{
    m_all.clear();
    QDir folder(m_folder);
    for (const QFileInfo &file : folder.entryInfoList({u'*' + ending}, QDir::Files | QDir::Readable | QDir::CaseSensitive)) {
        QFile from(file.filePath());
        if (file.size() > largest || !from.open(QIODevice::ReadOnly))
            continue;
        const QByteArray text = from.readAll();
        // As each line becomes a song on the screen.
        if (text.count('\n') > 4 * most)
            continue;
        const Sheet sheet = read(text);
        if (sheet.items.size() > most)
            continue;
        m_all[file.fileName().chopped(ending.size())] = sheet;
        // The folder says nothing about one that is written over in its place.
        m_watcher.addPath(file.filePath());
    }
    if (folder.exists())
        m_watcher.addPath(m_folder);
    findSongs();
    Q_EMIT changed();
}

/// What the library knows it by. "" for what can never be a song here, such as a station.
QString Playlists::keyOf(const QString &line) const
{
    if (line.startsWith("smb://"_L1))
        return line;
    if (line.startsWith("file://"_L1))
        return QDir::cleanPath(QUrl(line).toLocalFile());
    if (line.contains("://"_L1))
        return {};
    return QDir::cleanPath(QDir::isAbsolutePath(line) ? line : m_folder + u'/' + line);
}

void Playlists::findSongs()
{
    QSet<QString> keys;
    for (const Sheet &sheet : std::as_const(m_all))
        for (const Item &one : sheet.items)
            keys << keyOf(one.line);
    m_songs = m_library->find(keys);
}

Playlists::Item Playlists::itemOf(const Library::Piece &piece) const
{
    const QString key = Library::keyOf(piece);
    const QDir music = QFileInfo(m_folder).dir();
    // Within Music the way from here, so that the whole folder can be moved or copied.
    const QString line = key.startsWith(music.path() + u'/') ? QDir(m_folder).relativeFilePath(key) : key;
    const QString title = (piece.by.isEmpty() ? piece.title : piece.by + u" - "_s + piece.title).simplified();
    return {{u"#EXTINF:%1,%2"_s.arg(piece.length > 0 ? piece.length : -1).arg(title)}, line};
}

bool Playlists::save(const QString &name, const Sheet &sheet)
{
    QDir().mkpath(m_folder);
    QSaveFile file(fileOf(name));
    const QByteArray text = write(sheet);
    if (text.size() > largest || sheet.items.size() > most || !file.open(QIODevice::WriteOnly) || file.write(text) != text.size() || !file.commit()) {
        Q_EMIT couldNotSave();
        return false;
    }
    m_all[name] = sheet;
    m_watcher.addPath(m_folder);
    m_watcher.addPath(fileOf(name));
    findSongs();
    Q_EMIT changed();
    return true;
}

/// As a file can be called, and as nothing in the folder is called yet.
QString Playlists::freeName(const QString &name) const
{
    QString out = name.simplified().replace(u'/', u'-');
    while (out.startsWith(u'.'))
        out.remove(0, 1);
    while (out.toUtf8().size() > 200)
        out.chop(1);
    out = out.trimmed();
    if (out.isEmpty())
        return {};
    for (int i = 1;; ++i)
        if (const QString one = i == 1 ? out : out + u' ' + QString::number(i); !QFileInfo::exists(fileOf(one)))
            return one;
}

QStringList Playlists::songsOfAlbum(const QString &album) const
{
    QStringList ids;
    for (const auto &one : m_library->pieces(album))
        ids << one.place + u'\n' + one.path;
    return ids;
}

int Playlists::add(const QString &name, const QStringList &ids)
{
    if (!has(name)) {
        Q_EMIT notThere();
        return -1;
    }
    Sheet sheet = m_all[name];
    QSet<QString> there, wanted;
    for (const Item &one : std::as_const(sheet.items))
        there << keyOf(one.line);
    for (const QString &id : ids)
        wanted << Library::keyOf(id);
    const auto songs = m_library->find(wanted);
    if (songs.isEmpty() && !ids.isEmpty()) {
        Q_EMIT notThere();
        return -1;
    }
    int added = 0;
    for (const QString &id : ids) {
        const QString key = Library::keyOf(id);
        // A name with the end of a line in it would be two lines.
        if (!songs.contains(key) || there.contains(key) || key.contains(u'\n') || key.contains(u'\r'))
            continue;
        there << key;
        sheet.items << itemOf(songs[key]);
        ++added;
    }
    return !added ? 0 : save(name, sheet) ? added : -1;
}

QString Playlists::make(const QString &name, const QStringList &ids)
{
    const QString is = freeName(name);
    if (is.isEmpty() || !save(is, {}))
        return {};
    if (!ids.isEmpty() && add(is, ids) < 0) {
        // Not an empty one that nobody asked for.
        QFile::remove(fileOf(is));
        look();
        return {};
    }
    return is;
}

bool Playlists::take(const QString &name, int at, const QString &line)
{
    Sheet sheet = m_all.value(name);
    if (at < 0 || at >= sheet.items.size() || sheet.items[at].line != line)
        return false;
    sheet.items.removeAt(at);
    return save(name, sheet);
}

bool Playlists::move(const QString &name, int from, int to, const QString &line)
{
    Sheet sheet = m_all.value(name);
    if (from < 0 || from >= sheet.items.size() || to < 0 || to >= sheet.items.size() || sheet.items[from].line != line)
        return false;
    sheet.items.move(from, to);
    return save(name, sheet);
}

QString Playlists::rename(const QString &name, const QString &to)
{
    if (!has(name) || to.simplified() == name)
        return name;
    const QString is = freeName(to);
    if (is.isEmpty() || !QFile::rename(fileOf(name), fileOf(is))) {
        Q_EMIT couldNotSave();
        return {};
    }
    Q_EMIT renamed(name, is);
    look();
    return is;
}

bool Playlists::remove(const QString &name)
{
    if (!has(name))
        return false;
    // Qt's way into the bin needs this folder, which a new account may not have.
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation));
    if (!QFile::moveToTrash(fileOf(name))) {
        Q_EMIT couldNotSave();
        return false;
    }
    Q_EMIT removed(name);
    look();
    return true;
}

QVariantList Playlists::all() const
{
    QStringList names = m_all.keys();
    QCollator order;
    order.setNumericMode(true);
    order.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(names.begin(), names.end(), order);
    QVariantList out;
    for (const QString &name : std::as_const(names)) {
        QString cover;
        const auto &items = m_all[name].items;
        for (const Item &one : items)
            if (cover = m_songs.value(keyOf(one.line)).cover; !cover.isEmpty())
                break;
        out << QVariantMap{{u"kind"_s, u"playlist"_s}, {u"id"_s, name}, {u"name"_s, name}, {u"count"_s, items.size()}, {u"cover"_s, cover}};
    }
    return out;
}

QVariantMap Playlists::list(const QString &name) const
{
    if (!has(name))
        return {};
    QVariantList songs;
    QString cover;
    int length = 0;
    for (const Item &one : m_all[name].items) {
        const auto song = m_songs.constFind(keyOf(one.line));
        QVariantMap about{{u"line"_s, one.line}, {u"number"_s, songs.size() + 1}, {u"there"_s, song != m_songs.constEnd()}};
        if (song != m_songs.constEnd()) {
            about.insert({{u"title"_s, song->title}, {u"by"_s, song->by}, {u"length"_s, song->length}, {u"id"_s, QString(song->place + u'\n' + song->path)}});
            if (cover.isEmpty())
                cover = song->cover;
        } else {
            // On a stick that is not plugged in, for example. The file has its name.
            QString said;
            int lasts = 0;
            for (const QString &line : one.above)
                if (line.startsWith("#EXTINF:"_L1)) {
                    said = line.section(u',', 1).simplified().left(300);
                    lasts = line.sliced(8).section(u',', 0, 0).section(u' ', 0, 0).toInt();
                }
            about.insert({{u"title"_s, said.isEmpty() ? songs::titleOf(one.line) : said}, {u"by"_s, QString()}, {u"length"_s, qBound(0, lasts, 1'000'000)}, {u"id"_s, QString()}});
        }
        length += about[u"length"_s].toInt();
        songs << about;
    }
    return {{u"kind"_s, u"playlist"_s}, {u"id"_s, name}, {u"name"_s, name}, {u"cover"_s, cover}, {u"length"_s, length}, {u"songs"_s, songs}};
}

QList<Library::Piece> Playlists::pieces(const QString &name, int &at) const
{
    QList<Library::Piece> out;
    const Sheet sheet = m_all.value(name);
    int place = 0;
    for (int i = 0; i < sheet.items.size(); ++i) {
        if (i == at)
            place = int(out.size());
        if (const auto song = m_songs.constFind(keyOf(sheet.items[i].line)); song != m_songs.constEnd())
            out << *song;
    }
    // The ones from there on are all missing.
    at = place < out.size() ? place : 0;
    return out;
}
