// Makes albums out of songs: what belongs together, what it is called, and which picture is its cover. It
// knows no disk and no screen, and tests/songs.cpp tests it.
#pragma once
#include <QJsonObject>
#include <QList>
#include <QString>

namespace songs {

struct Song {
    QString path = {};   // In its place
    QString folder = {}; // The same without its name
    qint64 size = 0, date = 0;
    QString title = {}, artist = {}, album = {}, by = {}; // "by": who the whole album is by, where that is written down
    int number = 0, disc = 0, year = 0, length = 0; // in seconds
    bool picture = false; // It has one inside
    bool known = false;   // It was looked into, whether it said anything or not
    bool operator==(const Song &) const = default;
};
/// A picture beside the songs.
struct Picture { QString path, folder; qint64 size = 0, date = 0; };

struct Album {
    QString id = {}, name = {}, by = {};
    int year = 0;
    qint64 date = 0;   // Of its newest song
    QString cover = {};     // Beside the songs, or "" for the one inside of `inside`
    QString coverStamp = {};
    int inside = -1;   // The song that has one
    bool loose = false; // No album, just songs in a folder
    QList<Song> songs = {};
};

bool isSong(const QString &name);
/// How good its name is for a cover, or 0 for none.
int coverRank(const QString &name);
/// TOPS: folders where songs lie that belong to no album, such as Music itself.
QList<Album> albumsOf(const QList<Song> &all, const QList<Picture> &pictures, const QStringList &tops);
/// Without the number in front and the ending.
QString titleOf(const QString &path);
/// Every word of what was typed is somewhere in one of these.
bool finds(const QString &typed, const QStringList &in);

QJsonObject pack(const Song &song);
Song unpack(const QJsonObject &from);

}
