#include "songs.h"
#include <QCollator>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace songs {

bool isSong(const QString &name)
{
    static const QSet<QString> endings{u"mp3"_s, u"flac"_s, u"ogg"_s, u"oga"_s, u"opus"_s, u"m4a"_s, u"m4b"_s, u"aac"_s, u"wav"_s, u"aif"_s, u"aiff"_s, u"wma"_s, u"ape"_s, u"wv"_s, u"mpc"_s, u"dsf"_s};
    // "._Song.mp3" is what a Mac leaves beside each file.
    return !name.startsWith(u'.') && name.contains(u'.') && endings.contains(name.section(u'.', -1).toLower());
}

int coverRank(const QString &name)
{
    static const QRegularExpression picture(u"^(.*)\\.(jpe?g|png|webp)$"_s, QRegularExpression::CaseInsensitiveOption);
    const auto found = picture.match(name);
    if (!found.hasMatch() || name.startsWith(u'.'))
        return 0;
    const QString stem = found.captured(1).toLower();
    static const QStringList best{u"cover"_s, u"folder"_s, u"front"_s, u"album"_s, u"albumart"_s};
    if (const auto at = best.indexOf(stem); at >= 0)
        return 100 - int(at);
    return stem.contains("front"_L1) || stem.contains("cover"_L1) ? 50 : 1;
}

QString titleOf(const QString &path)
{
    QString name = path.section(u'/', -1);
    name = name.left(name.lastIndexOf(u'.')).replace(u'_', u' ').simplified();
    static const QRegularExpression number(u"^(?:\\d{1,2}[-.])?\\d{1,3}(?:\\s*[-.)]\\s*|\\s+)(?=\\S*\\p{L})"_s);
    const QString rest = QString(name).remove(number);
    return rest.isEmpty() ? name : rest;
}

static int numberIn(const QString &path)
{
    static const QRegularExpression number(u"^(?:\\d{1,2}[-.])?(\\d{1,3})\\b"_s);
    return number.match(path.section(u'/', -1)).captured(1).toInt();
}

/// "Album/CD 2" belongs to "Album".
static QString withoutDisc(const QString &folder, int *disc = nullptr)
{
    static const QRegularExpression one(u"^(?:cd|dis[ck]|disque|disco)[\\s_-]*(\\d{1,2})$"_s, QRegularExpression::CaseInsensitiveOption);
    const auto found = one.match(folder.section(u'/', -1));
    if (disc)
        *disc = found.captured(1).toInt();
    return found.hasMatch() ? folder.section(u'/', 0, -2) : folder;
}

QList<Album> albumsOf(const QList<Song> &all, const QList<Picture> &pictures, const QStringList &tops)
{
    QList<Album> albums;
    QHash<QString, qsizetype> places;
    QHash<QString, QSet<QString>> inFolder; // Which albums
    for (Song song : all) {
        int disc = 0;
        const QString folder = withoutDisc(song.folder, &disc);
        const bool loose = song.album.isEmpty() && tops.contains(song.folder);
        // Without a name for whom it is by, two albums called "Live" differ by their folders.
        const QString key = !song.album.isEmpty() ? u"a\n"_s + song.album.toCaseFolded() + u'\n' + (song.by.isEmpty() ? u'/' + folder : song.by.toCaseFolded()) : u"f\n"_s + folder;
        inFolder[song.folder] << key;
        inFolder[folder] << key;
        if (!song.disc)
            song.disc = disc;
        if (!song.number)
            song.number = numberIn(song.path);
        if (song.title.isEmpty())
            song.title = titleOf(song.path);
        auto at = places.constFind(key);
        if (at == places.constEnd()) {
            Album album{.id = key, .name = song.album, .by = song.by, .loose = loose};
            if (album.name.isEmpty() && !loose)
                album.name = folder.section(u'/', -1).replace(u'_', u' ').simplified();
            at = places.insert(key, albums.size());
            albums << album;
        }
        albums[*at].songs << song;
    }
    QHash<QString, QList<const Picture *>> beside;
    for (const Picture &picture : pictures)
        beside[picture.folder] << &picture;
    QCollator names;
    names.setNumericMode(true);
    names.setCaseSensitivity(Qt::CaseInsensitive);
    for (Album &album : albums) {
        std::stable_sort(album.songs.begin(), album.songs.end(), [&](const Song &a, const Song &b) {
            // Songs of a folder without numbers of their own go by their names.
            if (a.disc != b.disc)
                return a.disc < b.disc;
            if (a.number != b.number && !album.loose)
                return a.number < b.number;
            return names.compare(a.path, b.path) < 0;
        });
        QStringList artists;
        for (const Song &song : std::as_const(album.songs)) {
            album.date = qMax(album.date, song.date);
            album.year = qMax(album.year, song.year);
            if (!song.artist.isEmpty() && !artists.contains(song.artist, Qt::CaseInsensitive))
                artists << song.artist;
        }
        if (album.by.isEmpty() && artists.size() == 1)
            album.by = artists.first();
        for (qsizetype i = 0; i < album.songs.size() && album.inside < 0; ++i)
            if (album.songs[i].picture)
                album.inside = int(i);
        // In a folder with several albums a picture belongs to none of them for sure.
        int rank = 0;
        const QString folder = album.songs.first().folder;
        for (const QString &where : {folder, withoutDisc(folder)}) {
            if (album.loose || inFolder.value(where).size() > 1)
                continue;
            for (const Picture *picture : beside.value(where)) {
                int good = coverRank(picture->path.section(u'/', -1));
                if (good == 1 && (beside.value(where).size() > 1 || tops.contains(where) || where != folder))
                    good = 0;
                if (good > rank) {
                    rank = good;
                    album.cover = picture->path;
                    album.coverStamp = QString::number(picture->size) + u'/' + QString::number(picture->date);
                }
            }
        }
        // Any picture at all is less sure than the one inside.
        if (rank == 1 && album.inside >= 0)
            album.cover.clear();
    }
    return albums;
}

static QString plain(const QString &text)
{
    // "Beyonce" also finds "Beyoncé".
    QString out;
    for (const QChar c : text.normalized(QString::NormalizationForm_KD).toCaseFolded())
        if (c.category() != QChar::Mark_NonSpacing)
            out += c;
    return out;
}

bool finds(const QString &typed, const QStringList &in)
{
    const QString all = plain(in.join(u'\n'));
    const QStringList words = plain(typed).split(u' ', Qt::SkipEmptyParts);
    return std::all_of(words.begin(), words.end(), [&](const QString &word) { return all.contains(word); });
}

QJsonObject pack(const Song &one)
{
    QJsonObject out{{u"path"_s, one.path}, {u"size"_s, one.size}, {u"date"_s, one.date}};
    for (const auto &[name, value] : {std::pair{u"title"_s, one.title}, {u"artist"_s, one.artist}, {u"album"_s, one.album}, {u"by"_s, one.by}})
        if (!value.isEmpty())
            out[name] = value;
    for (const auto &[name, value] : {std::pair{u"number"_s, one.number}, {u"disc"_s, one.disc}, {u"year"_s, one.year}, {u"length"_s, one.length}, {u"picture"_s, int(one.picture)}})
        if (value)
            out[name] = value;
    return out;
}

Song unpack(const QJsonObject &from)
{
    Song song{.path = from[u"path"].toString(), .size = from[u"size"].toInteger(), .date = from[u"date"].toInteger()};
    song.folder = song.path.section(u'/', 0, -2);
    const auto text = [&](const char *name) { return from[QLatin1StringView(name)].toString().simplified().left(300); };
    song.title = text("title");
    song.artist = text("artist");
    song.album = text("album");
    song.by = text("by");
    const auto number = [&](const char *name, int most) { const int is = from[QLatin1StringView(name)].toInt(); return is < 0 || is > most ? 0 : is; };
    song.number = number("number", 9999);
    song.disc = number("disc", 99);
    song.year = number("year", 9999);
    song.length = number("length", 1'000'000);
    song.picture = from[u"picture"].toInt() || from[u"picture"].toBool();
    song.known = true;
    return song;
}

}
