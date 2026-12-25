// What can be told from names and bytes alone, without a screen or a stick: the tests use it alone.
#pragma once
#include <QByteArrayView>
#include <QDateTime>
#include <QIODevice>
#include <QList>
#include <QString>

namespace reading {

enum class Kind { Nothing, Photo, Video };

struct Item {
    QString path;
    QString folder; // From the top of the stick or folder it was found in, "" for the top itself.
    bool video = false;
    qint64 size = 0;
    qint64 date = 0; // When it was taken, in milliseconds, as well as that is known.
};

struct Album {
    QString folder; // As in Item. "*" is everything in one place.
    QString name;
    QString about;  // Where the folder is, if another one has the same name.
    QList<Item> items; // Newest first.
};

struct Row { // Of the grid: the heading of a month, or a few photos beside each other.
    QString head;
    int first = 0, count = 0;
};

Kind kindOf(const QString &name);
/// Folders that hold what programs keep for themselves, and no one's photos.
bool skipFolder(const QString &name, const QString &folder);
/// Leaves out what a camera stored twice: the short film of an iPhone's "live" photo, and the raw
/// file beside the finished one.
QList<Item> withoutTwins(const QList<Item> &items);

/// HEIC and AVIF photos, as MP4 videos, are made of boxes, and have their date anywhere.
bool isBoxes(QByteArrayView start);
/// The date a camera wrote into a photo. It is given the first piece of the file, from anyone.
QDateTime dateInPhoto(QByteArrayView start);
/// The same for a video in an MP4 or MOV file.
QDateTime dateInVideo(QIODevice *file);
/// Phones and messengers put the date into the name, and messengers take it out of the photo.
QDateTime dateInName(const QString &name);

/// What to call a video: its name, or the date if a camera, a phone or a messenger made up the name.
QString titleOf(const QString &name, const QString &when);

/// Everything first, then the folders, the one with the newest photo first.
QList<Album> albumsOf(const QList<Item> &items, const QString &everything, const QString &loose, const QString &camera);
QList<Row> rowsOf(const QList<Item> &items, int columns, const QLocale &locale);

}
