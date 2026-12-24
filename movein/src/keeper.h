// Writes down what arrives. It has a thread of its own, since a slow disk may take seconds and the
// screen and the network go on meanwhile.
//
// A file gets its name only once all of it is really on the disk. So after a power cut there is
// either the whole file or none, and whoever starts over gets just what is missing. Making sure of
// that takes long, so it is done for many small files at once.
#pragma once
#include "place.h"
#include <QFile>
#include <QJsonArray>
#include <QObject>
#include <QTimer>
#include <atomic>
#include <memory>

class Keeper : public QObject
{
    Q_OBJECT
public:
    explicit Keeper(QObject *parent = nullptr);
    ~Keeper() override;
    /// Takes away what was half there when the device was turned off.
    static void tidy();

    /// Never filled up: a device without room cannot update itself, or even sign in.
    static constexpr qint64 leaveFree = 1024LL * 1024 * 1024;
    /// How much is free where a folder is. A test can say something else.
    static qint64 (*room)(const QString &folder);
    /// Whether what was written is on the disk. The same.
    static bool (*sync)(int file);
    /// Whether this edition has an app that shows contacts. The same.
    static bool (*hasContacts)();

    /// How much was handed over and not looked at yet.
    std::atomic<qint64> waiting = 0;

public Q_SLOTS:
    /// Which of these are not here yet: [{ i, shelf, path, size, when }]
    /// `weight` is what this took in `waiting`. The same below.
    void check(const QJsonArray &files, qint64 weight = 0);
    /// `when` it was last changed, in milliseconds since 1970, or 0.
    void begin(int id, const QString &shelf, const QString &path, qint64 size, qint64 when, qint64 weight = 0);
    void take(const QByteArray &part, qint64 weight = 0);
    /// The old device could not read on.
    void stop(qint64 weight = 0);
    /// Finishes what is whole, and drops the rest.
    void leave();
    /// The same, and says when that is done: until then there are answers for whoever was here before.
    void turn(int visit);

Q_SIGNALS:
    void turned(int visit);
    void checked(const QJsonArray &want, const QJsonArray &have, qint64 room);
    void got(qint64 bytes);
    /// These are safe. `same` of them were here already, and `what` the others are: { pictures: 3 }
    void kept(const QJsonArray &ids, int same, const QJsonObject &what);
    /// `why` is a word that the page knows: "room", "name" or "disk".
    void refused(int id, const QString &why);

private:
    struct One {
        int id = 0;
        place::Shelf shelf = place::Shelf::Documents;
        QString temp, folder, name;
        qint64 size = 0, when = 0;
    };
    void whole();
    void settle();
    /// 0 if it did not work, 1 if it is new, 2 if the same was there.
    int put(const One &one);
    int putContacts(const One &one);
    void drop();
    void refuse(int id, const QString &why);
    /// Takes away the folders for what is half there, if nothing is in them.
    void clear();
    std::unique_ptr<QFile> m_file;
    One m_now;
    qint64 m_written = 0, m_unsafe = 0;
    QList<One> m_whole;
    QTimer m_soon;
};
