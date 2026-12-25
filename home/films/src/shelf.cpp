#include "shelf.h"
#include "../../photos/src/read.h"
#include <QCryptographicHash>
#include <QDate>
#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>
#include <algorithm>
#include <map>

using namespace Qt::StringLiterals;
using Rule = QRegularExpression;

namespace shelf {

static constexpr auto anyCase = Rule::CaseInsensitiveOption | Rule::UseUnicodePropertiesOption;

static QString fileOf(const QString &path) { return path.section(u'/', -1); }
static QString above(const QString &path) { return path.contains(u'/') ? path.section(u'/', 0, -2) : QString(); }
static QString stemOf(const QString &path)
{
    const QString name = fileOf(path);
    const qsizetype dot = name.lastIndexOf(u'.');
    return dot > 0 ? name.left(dot) : name;
}

Kind kindOf(const QString &name)
{
    if (name.startsWith(u'.'))
        return Kind::Nothing;
    const QString end = name.section(u'.', -1).toLower();
    if (!name.contains(u'.'))
        return Kind::Nothing;
    if (end == "nfo"_L1)
        return Kind::Notes;
    // Kodi once called its pictures .tbn.
    if (end == "jpg"_L1 || end == "jpeg"_L1 || end == "png"_L1 || end == "webp"_L1 || end == "tbn"_L1)
        return Kind::Picture;
    return end == "ts"_L1 || end == "ogv"_L1 || reading::kindOf(name) == reading::Kind::Video ? Kind::Film : Kind::Nothing;
}

bool skipFolder(const QString &name)
{
    static const QSet<QString> discs = {u"video_ts"_s, u"audio_ts"_s, u"bdmv"_s, u"certificate"_s};
    // Begin with a mark: "#recycle" and "@eaDir" of network drives, "$RECYCLE.BIN" of Windows.
    return reading::skipFolder(name, name) || name.startsWith(u'@') || name.startsWith(u'#') || name.startsWith(u'$') || discs.contains(name.toLower());
}

Notes notesIn(const QByteArray &text)
{
    Notes notes;
    QXmlStreamReader xml(text);
    // One that defines words of its own (a DTD) is refused. Kodi and Jellyfin write none, and a small file
    // can be made to become gigabytes that way.
    while (!xml.atEnd() && !xml.isStartElement())
        if (xml.readNext() == QXmlStreamReader::DTD)
            return {};
    if (!xml.isStartElement())
        return {};
    // Some have the address of a website after the end, which is no XML any more. What came before counts.
    const auto root = xml.name();
    notes.about = root == "movie"_L1 ? Notes::About::Film : root == "tvshow"_L1 ? Notes::About::Series : root == "episodedetails"_L1 ? Notes::About::Episode : Notes::About::Nothing;
    if (notes.about == Notes::About::Nothing)
        return {};
    while (xml.readNextStartElement()) {
        const QString name = xml.name().toString();
        if (name != "title"_L1 && name != "sorttitle"_L1 && name != "plot"_L1 && name != "year"_L1 && name != "premiered"_L1 && name != "season"_L1 && name != "episode"_L1) {
            xml.skipCurrentElement();
            continue;
        }
        const QString said = xml.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
        bool isNumber = false;
        const int number = said.left(name == "premiered"_L1 ? 4 : 9).toInt(&isNumber);
        if (name == "title"_L1)
            notes.title = said.simplified().left(300);
        else if (name == "sorttitle"_L1)
            notes.sort = said.simplified().left(300);
        else if (name == "plot"_L1)
            notes.plot = said.left(4000);
        else if (!isNumber || number < 0)
            continue;
        else if (name == "season"_L1)
            notes.season = number;
        else if (name == "episode"_L1)
            notes.episode = number;
        else if (number > 1870 && number < 3000 && (name == "year"_L1 || !notes.year))
            notes.year = number;
    }
    return notes;
}

int seasonOf(const QString &folder)
{
    static const Rule before(uR"(^(?:season|series|staffel|saison|temporada|stagione|сезон|الموسم|सीज़न|シーズン|시즌|s)[ ._-]*(\d{1,3})(?:\s*[\[(].*)?$)"_s, anyCase);
    static const Rule after(uR"(^(?:第\s*)?(\d{1,3})(?:\.?\s*(?:staffel|сезон)|\s*[季期]|\s*시즌|[ªa]?\s*temporada)$)"_s, anyCase);
    static const Rule special(uR"(^(?:specials?|extras? & specials?)$)"_s, anyCase);
    const QString name = folder.simplified();
    for (const Rule *rule : {&before, &after})
        if (const auto found = rule->match(name); found.hasMatch())
            return found.captured(1).toInt();
    return special.match(name).hasMatch() ? 0 : -1;
}

/// Without what is left over at the ends when something was cut out.
static QString tidy(QString text)
{
    // "Sherlock Jr. (1924)": this dot is of the name.
    static const Rule shortened(uR"(\p{L}\.\s+$)"_s);
    if (shortened.match(text).hasMatch())
        return tidy(text.trimmed().chopped(1)) + u'.';
    static const Rule empty(uR"([\[({]\s*[\])}])"_s), start(uR"(^[\s\-_.,:\])}]+)"_s), end(uR"([\s\-_.,:\[({]+$)"_s);
    return text.remove(empty).remove(start).remove(end).simplified();
}

/// How a file was made. No name goes on behind that.
static const Rule &technical()
{
    static const Rule rule(uR"((?<![\p{L}\d])(?:\d{3,4}[pi]|[48]k|uhd|hdr(?:10)?|x26[45]|h[ .]?26[45]|hevc|avc|av1|xvid|divx|blu-?ray|dvd(?:rip)?|remux|hdtv)(?![\p{L}\d]))"_s, anyCase);
    return rule;
}

Named named(const QString &stem, bool inSeason)
{
    Named said;
    QString text = stem;
    // Numbers of websites that know the film: "[tmdbid-123]".
    static const Rule known(uR"([\[({](?:tmdb|imdb|tvdb)(?:id)?[-=][^\])}]*[\])}])"_s, anyCase);
    text.remove(known);
    const bool spaced = text.trimmed().contains(u' ');
    if (!spaced)
        text.replace(u'_', u' ').replace(u'.', u' ');

    static const Rule part(uR"((?:^|[\s._-])(?:cd|dvd|part|pt|disc|disk)[\s._-]*(\d{1,2}|[a-d])$)"_s, anyCase);
    if (const auto found = part.match(text.trimmed()); found.hasMatch() && found.capturedStart() > 0) {
        const QString number = found.captured(1).toLower();
        said.part = number[0].isDigit() ? number.toInt() : number[0].unicode() - u'a' + 1;
        text = text.trimmed().left(found.capturedStart());
    }
    static const Rule episode(uR"((?<![\p{L}\d])s(\d{1,2})[\s._-]*e(\d{1,3})(?:[\s._-]*-?e\d{1,3})*(?!\d))"_s, anyCase), cross(uR"((?<![\p{L}\d])(\d{1,2})x(\d{2,3})(?![\p{L}\d]))"_s, anyCase);
    for (const Rule *rule : {&episode, &cross})
        if (const auto found = rule->match(text); found.hasMatch()) {
            said.season = found.captured(1).toInt();
            said.episode = found.captured(2).toInt();
            said.name = tidy(text.left(found.capturedStart()));
            said.rest = text.mid(found.capturedEnd());
            if (const auto made = technical().match(said.rest); made.hasMatch())
                said.rest.truncate(made.capturedStart());
            said.rest = tidy(said.rest);
            if (const Named inside = named(said.name); inside.year) {
                said.name = inside.name;
                said.year = inside.year;
            }
            return said;
        }
    if (inSeason) {
        static const Rule word(uR"((?<![\p{L}\d])(?:e|ep|episode|folge|épisode|episodio|episódio|серия|第|제)[\s._-]*(\d{1,3})(?!\d)(?:\s*[話集话화회])?)"_s, anyCase), first(uR"(^\s*(\d{1,3})(?![\p{L}\d]))"_s);
        for (const Rule *rule : {&word, &first})
            if (const auto found = rule->match(text); found.hasMatch()) {
                said.episode = found.captured(1).toInt();
                said.rest = text.mid(found.capturedEnd());
                if (const auto made = technical().match(said.rest); made.hasMatch())
                    said.rest.truncate(made.capturedStart());
                said.rest = tidy(said.rest);
                return said;
            }
    }

    // The year is the one in brackets, or the last one that ends the name. "Station 2049" can be a name,
    // and "Summer 1987 at the lake" is one as a whole.
    static const Rule bracketed(uR"([\[(]\s*(1[89]\d\d|20\d\d)\s*[\])])"_s), bare(uR"((?<![\p{L}\d])(1[89]\d\d|20\d\d)(?![\p{L}\d]))"_s), day(uR"(^[\s._-]\d\d[\s._-]\d\d(?!\d))"_s);
    const int latest = QDate::currentDate().year() + 1;
    qsizetype from = -1, to = -1;
    for (const Rule *rule : {&bracketed, &bare}) {
        for (auto all = rule->globalMatch(text); all.hasNext();) {
            const auto found = all.next();
            const QString rest = text.mid(found.capturedEnd());
            if (tidy(text.left(found.capturedStart())).isEmpty() || found.captured(1).toInt() > latest || day.match(rest).hasMatch())
                continue;
            const auto made = technical().match(rest);
            const bool ends = tidy(rest).isEmpty() || (made.hasMatch() && tidy(rest.left(made.capturedStart())).isEmpty()) || rest.trimmed().startsWith(u'[') || rest.trimmed().startsWith(u'(');
            if (rule == &bare && spaced && !ends)
                continue;
            said.year = found.captured(1).toInt();
            from = found.capturedStart();
            to = found.capturedEnd();
        }
        if (from >= 0)
            break;
    }
    if (from < 0)
        if (const auto made = technical().match(text); made.hasMatch() && !tidy(text.left(made.capturedStart())).isEmpty())
            from = to = made.capturedStart();
    said.name = tidy(from < 0 ? text : text.left(from));
    said.rest = from < 0 ? QString() : tidy(text.mid(to));
    return said;
}

/// To compare names: without accents, capitals and signs.
static QString plain(const QString &name)
{
    QString out;
    const QString apart = name.normalized(QString::NormalizationForm_KD).toCaseFolded();
    for (const QChar c : apart)
        if (c.isLetterOrNumber() || c.category() == QChar::Mark_SpacingCombining)
            out += c;
        else if (!c.isMark() && !out.endsWith(u' '))
            out += u' ';
    return out.trimmed();
}

bool finds(const QString &typed, const QString &name)
{
    const QString in = plain(name);
    const auto words = plain(typed).split(u' ', Qt::SkipEmptyParts);
    return std::all_of(words.begin(), words.end(), [&](const QString &word) { return in.contains(word); });
}

static QString sortedAs(const QString &name)
{
    static const Rule article(uR"(^(?:the|an?)\s+(?=\S))"_s, anyCase);
    return QString(name).remove(article);
}

Seen seen(qint64 place, qint64 duration)
{
    if (duration <= 0 || place <= 0)
        return Seen::No;
    if (place >= duration * 92 / 100)
        return Seen::Whole;
    // Whoever only had a look at it does not go on with it.
    return place >= qMin(60'000LL, duration / 20) ? Seen::Partly : Seen::No;
}

namespace {

struct Folder {
    QString name; // "" for the top of a place
    QHash<QString, const File *> pictures, notes; // By their names in small letters, without the ending
    bool hasFilms = false, hasSeasons = false;
    int titles = 0;
    QSet<QString> names; // Of the films in it that are no extras by their own names
};

struct One {
    const File *file;
    QString stem;
    Named said;
    const Notes *notes = nullptr;
};

QString keyOf(const File &file)
{
    const QByteArray what = fileOf(file.path).toUtf8() + '/' + QByteArray::number(file.size);
    return QString::fromLatin1(QCryptographicHash::hash(what, QCryptographicHash::Sha256).toHex().first(24));
}

/// Gives a title or an episode the first of these pictures that there is.
void picture(auto &to, const Folder &folder, const QStringList &names)
{
    for (const QString &name : names)
        if (const File *found = folder.pictures.value(name)) {
            to.picture = found->path;
            to.pictureStamp = QString::number(found->size) + u'/' + QString::number(found->date);
            return;
        }
}

}

bool isCover(const QString &path)
{
    static const QSet<QString> names = {u"poster"_s, u"folder"_s, u"cover"_s, u"default"_s, u"show"_s};
    return kindOf(fileOf(path)) == Kind::Picture && names.contains(stemOf(path).toLower());
}

QList<Title> titlesOf(const QList<File> &files)
{
    QHash<QString, Folder> folders;
    for (const File &file : files) {
        Folder &in = folders[above(file.path)];
        in.name = file.folder.section(u'/', -1);
        const QString stem = stemOf(file.path).toLower();
        switch (kindOf(fileOf(file.path))) {
        case Kind::Film: in.hasFilms = true; break;
        case Kind::Picture: in.pictures.insert(stem, &file); break;
        case Kind::Notes: in.notes.insert(stem, &file); break;
        default: break;
        }
    }
    const auto known = folders.keys();
    for (const QString &path : known)
        if (const QString up = above(path); seasonOf(folders[path].name) >= 0)
            folders[up].hasSeasons = true;

    // What comes with a film and is none. Only beside one: a folder "Clips" can be somebody's own.
    static const QSet<QString> extras = {u"behind the scenes"_s, u"deleted scenes"_s, u"interviews"_s, u"scenes"_s, u"samples"_s, u"sample"_s, u"shorts"_s, u"featurettes"_s,
        u"clips"_s, u"other"_s, u"extras"_s, u"trailers"_s, u"theme-music"_s, u"backdrops"_s};
    static const Rule extra(uR"((?:[-._ ](?:trailer|sample)|-(?:scene|clip|interview|behindthescenes|deleted|deletedscene|featurette|short|other|extra))\d*$)"_s, anyCase);
    static const Rule only(u"^(?:trailer|sample)\\d*$"_s, anyCase);
    for (const File &file : files)
        if (const QString stem = stemOf(file.path); kindOf(fileOf(file.path)) == Kind::Film && !extra.match(stem).hasMatch() && !only.match(stem).hasMatch())
            folders[above(file.path)].names << plain(named(stem).name);
    const auto isExtra = [&](const File &file, const QString &stem) {
        // At the top of a place, where many films are, "Clips" and "Shorts" are somebody's own too.
        QString path = above(file.path);
        for (QString folder = file.folder; folder.contains(u'/'); folder = above(folder), path = above(path))
            if (const Folder around = folders.value(above(path)); (around.hasFilms || around.hasSeasons) && extras.contains(folder.section(u'/', -1).toLower()))
                return true;
        const Folder &in = folders[above(file.path)];
        if (only.match(stem).hasMatch())
            return !in.name.isEmpty() && !in.names.isEmpty();
        const auto found = extra.match(stem);
        if (!found.hasMatch() || found.capturedStart() == 0)
            return false;
        const QString of = stem.first(found.capturedStart());
        return in.names.contains(plain(named(of).name)) || (of.compare("movie"_L1, Qt::CaseInsensitive) == 0 && !in.names.isEmpty());
    };

    std::map<QString, QList<One>> films, series;
    for (const File &file : files) {
        if (kindOf(fileOf(file.path)) != Kind::Film)
            continue;
        const QString dir = above(file.path), stem = stemOf(file.path);
        const Folder &in = folders[dir];
        if (isExtra(file, stem))
            continue;
        One one{&file, stem, {}, nullptr};
        if (const File *beside = in.notes.value(stem.toLower()))
            one.notes = &beside->notes;
        const int season = seasonOf(in.name);
        one.said = named(stem, season >= 0);
        if (one.notes && one.notes->about == Notes::About::Episode && one.notes->episode >= 0) {
            one.said.season = one.notes->season;
            one.said.episode = one.notes->episode;
        }
        if (one.said.episode >= 0) {
            if (one.said.season < 0)
                one.said.season = qMax(season, 0);
            series[season >= 0 ? above(dir) : dir] << one;
            continue;
        }
        // What a phone or a camera named is a home video, and Photos shows those by their dates.
        if (reading::titleOf(fileOf(file.path), u"?"_s) == "?"_L1 && !one.notes && !in.pictures.contains(stem.toLower()) && !in.pictures.contains(stem.toLower() + "-poster"_L1))
            continue;
        films[dir + u'\n' + plain(one.said.name) + u'\n' + QString::number(one.said.year)] << one;
    }

    QList<Title> titles;
    for (const auto &[group, some] : films)
        ++folders[group.section(u'\n', 0, 0)].titles;
    for (auto &[group, some] : films) {
        const Folder &in = folders[group.section(u'\n', 0, 0)];
        const bool alone = in.titles == 1 && !in.name.isEmpty();
        std::sort(some.begin(), some.end(), [](const One &a, const One &b) { return a.said.part != b.said.part ? a.said.part < b.said.part : a.stem < b.stem; });
        // Pieces of one film are in a folder of their own, and none is missing. Else "Part 2" is a film.
        bool pieces = alone && some.size() > 1;
        for (int i = 0; pieces && i < some.size(); ++i)
            pieces = some[i].said.part == i + 1;
        QList<QList<One>> made;
        if (pieces || std::none_of(some.begin(), some.end(), [](const One &one) { return one.said.part > 0; }))
            made << some;
        else
            for (const One &one : std::as_const(some))
                made << QList<One>{one};
        for (const QList<One> &same : std::as_const(made)) {
            const One &first = same.first();
            Title title;
            title.id = first.file->path;
            title.name = first.said.name;
            title.year = first.said.year;
            if (!pieces && first.said.part)
                title.name = tidy(QString(first.stem).replace(u'_', u' ').remove(u"(%1)"_s.arg(first.said.year))); // With its "Part 2"
            const Notes *notes = first.notes;
            if (!notes && alone)
                if (const File *movie = in.notes.value(u"movie"_s))
                    notes = &movie->notes;
            if (alone) {
                static const Rule nothing(u"^(?:movie|film|video|main|title[ _]?t?\\d*)$"_s, anyCase);
                const Named folder = named(in.name);
                if ((!title.year && folder.year) || nothing.match(title.name).hasMatch()) {
                    title.name = folder.name;
                    title.year = folder.year;
                }
            }
            if (notes && notes->about == Notes::About::Film) {
                if (!notes->title.isEmpty())
                    title.name = notes->title;
                if (notes->year)
                    title.year = notes->year;
                title.sort = notes->sort;
                title.plot = notes->plot;
            }
            for (const One &one : same) {
                const QString stem = one.stem.toLower();
                if (title.picture.isEmpty())
                    picture(title, in, {stem + "-poster"_L1, stem, stem + "-cover"_L1});
            }
            if (title.picture.isEmpty() && alone)
                picture(title, in, {u"poster"_s, u"folder"_s, u"cover"_s, u"default"_s, u"movie"_s});
            if (pieces) {
                Piece whole{.key = keyOf(*first.file)};
                for (const One &one : same) {
                    whole.files << one.file->path;
                    whole.size += one.file->size;
                    whole.date = qMax(whole.date, one.file->date);
                    whole.came = qMax(whole.came, one.file->came);
                }
                title.pieces << whole;
            } else {
                for (const One &one : same)
                    title.pieces << Piece{.files = {one.file->path}, .name = same.size() > 1 ? one.said.rest : QString(), .key = keyOf(*one.file), .size = one.file->size, .date = one.file->date, .came = one.file->came};
            }
            titles << title;
        }
    }

    std::map<QString, Title> shows;
    for (const auto &[dir, some] : series) {
        const Folder top = folders.value(dir);
        const File *about = top.notes.value(u"tvshow"_s);
        for (const One &one : some) {
            const bool seasoned = seasonOf(folders[above(one.file->path)].name) >= 0;
            // A folder with seasons in it is named after the series. In others it is the files that say it.
            const QString name = above(one.file->path) == dir ? top.name : one.file->folder.section(u'/', -2, -2);
            Named called = named(name);
            if (!about && !one.said.name.isEmpty() && (!seasoned || called.name.isEmpty()))
                called = one.said;
            const Notes *notes = about && about->notes.about == Notes::About::Series ? &about->notes : nullptr;
            if (notes && !notes->title.isEmpty())
                called.name = notes->title;
            if (notes && notes->year)
                called.year = notes->year;
            if (called.name.isEmpty())
                called.name = one.stem;
            Title &show = shows[plain(called.name) + u'\n' + QString::number(called.year)];
            if (show.pieces.isEmpty()) {
                show.id = u"series:"_s + plain(called.name) + u' ' + QString::number(called.year);
                show.name = called.name;
                show.year = called.year;
                show.series = true;
            }
            if (notes) {
                show.sort = notes->sort;
                show.plot = notes->plot;
            }
            if (show.picture.isEmpty() && !name.isEmpty())
                picture(show, top, {u"poster"_s, u"folder"_s, u"cover"_s, u"default"_s, u"show"_s});
            if (show.picture.isEmpty() && seasoned)
                picture(show, folders[above(one.file->path)], {u"poster"_s, u"folder"_s, u"cover"_s});
            const QString stem = one.stem.toLower();
            show.pieces << Piece{.files = {one.file->path}, .name = one.notes && !one.notes->title.isEmpty() ? one.notes->title : one.said.rest, .season = one.said.season, .episode = one.said.episode, .key = keyOf(*one.file), .size = one.file->size, .date = one.file->date, .came = one.file->came};
            picture(show.pieces.last(), folders[above(one.file->path)], {stem + "-thumb"_L1, stem});
        }
    }
    for (auto &[key, show] : shows) {
        // Specials come last, as nobody begins with them.
        std::stable_sort(show.pieces.begin(), show.pieces.end(), [](const Piece &a, const Piece &b) {
            if (a.season != b.season)
                return (a.season == 0 ? 1000 : a.season) < (b.season == 0 ? 1000 : b.season);
            return a.episode != b.episode ? a.episode < b.episode : a.files.first() < b.files.first();
        });
        titles << show;
    }
    for (Title &title : titles) {
        if (title.sort.isEmpty())
            title.sort = sortedAs(title.name);
        for (const Piece &piece : std::as_const(title.pieces))
            title.date = qMax(title.date, qMax(piece.date, piece.came));
    }
    return titles;
}

}
