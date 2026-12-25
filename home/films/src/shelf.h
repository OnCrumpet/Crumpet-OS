// Makes films and series out of names of files: what belongs together, what it is called, and which
// picture beside it is its cover. It knows no disk and no screen, and tests/shelf.cpp tests it.
#pragma once
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

namespace shelf {

enum class Kind { Nothing, Film, Picture, Notes };
/// By the ending of its name.
Kind kindOf(const QString &name);
/// Folders that programs keep for themselves, such as the small pictures of a network drive. Also discs
/// that were copied as folders: their pieces are no films, and the player cannot join them.
bool skipFolder(const QString &name);

/// What a .nfo file beside a film says. Kodi and Jellyfin write and read them.
struct Notes {
    enum class About { Nothing, Film, Series, Episode } about = About::Nothing;
    QString title, sort, plot;
    int year = 0, season = -1, episode = -1;
    bool operator==(const Notes &) const = default;
};
Notes notesIn(const QByteArray &text);

struct File {
    QString path;
    QString folder; // From the top of its place, "" for the top itself.
    qint64 size = 0, date = 0;
    Notes notes = {};
    qint64 came = 0; // When it was put there, as a copy often keeps the date of the first one. 0: not known
};

/// What a name says. "The General (1926) - 1080p": name, year and rest.
struct Named {
    QString name, rest;
    int year = 0, season = -1, episode = -1, part = 0;
};
/// STEM is without its ending. IN_SEASON: it is in a folder "Season 1", where a number is an episode.
Named named(const QString &stem, bool inSeason = false);
/// The number of a folder like "Season 1" or "Staffel 1", 0 for specials, -1 for any other.
int seasonOf(const QString &folder);

/// One thing to play: a film, one of its versions, or an episode.
struct Piece {
    QStringList files = {}; // One after the other, if it was cut into several.
    QString name = {}; // Of an episode or a version, "" if nothing is known
    int season = -1, episode = -1;
    QString picture = {}; // Of an episode
    QString pictureStamp = {};
    QString key = {};  // By which it is known again. Not its name: that is not written down for a visitor's stick.
    qint64 size = 0, date = 0, came = 0;
};
struct Title {
    QString id, name, sort, plot, picture;
    QString pictureStamp; // Is another when there is another cover under the same name
    int year = 0;
    bool series = false;
    QList<Piece> pieces;
    qint64 date = 0; // When the newest piece came, or was made
};

/// Whether it is the cover of whatever the folder has in it.
bool isCover(const QString &path);
QList<Title> titlesOf(const QList<File> &files);

/// Whether somebody who typed this looks for that name. Accents and capitals do not matter.
bool finds(const QString &typed, const QString &name);

/// Nothing to go on from, in the middle, or seen to the end.
enum class Seen { No, Partly, Whole };
Seen seen(qint64 place, qint64 duration);

}
