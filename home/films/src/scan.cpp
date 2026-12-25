#include "scan.h"
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

using namespace Qt::StringLiterals;
using shelf::File, shelf::Notes;

static constexpr int most = 200'000, deepest = 12;

namespace scan {

Found look(const QString &root, const QStringList &tops, const QList<File> &known, const std::atomic_bool &stop, const std::function<void(const Found &)> &sofar)
{
    QHash<QString, const File *> before;
    for (const File &file : known)
        if (file.notes != Notes())
            before.insert(file.path, &file);
    Found found;
    struct Folder { QString path, name; int depth; };
    QList<Folder> todo;
    for (const QString &top : tops)
        todo << Folder{top, {}, 0};
    QElapsedTimer since;
    since.start();
    qint64 wait = soon;
    while (!todo.isEmpty() && found.files.size() < most) {
        const Folder folder = todo.takeFirst();
        const QString here = root + folder.path;
        // A folder that went away meanwhile is no failure, a drive that stopped answering is one.
        if (!QFileInfo(here).isDir() || !QFileInfo(here).isReadable()) {
            if (folder.depth == 0 && !root.isEmpty())
                found.whole = false;
            continue;
        }
        found.folders << folder.path;
        QList<File> files;
        bool films = false;
        QDirIterator all(here, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks | QDir::Readable);
        while (all.hasNext()) {
            if (stop) {
                found.whole = false;
                return found;
            }
            const QFileInfo file = all.nextFileInfo();
            const QString name = file.fileName();
            if (file.isDir()) {
                if (folder.depth < deepest && !shelf::skipFolder(name))
                    todo << Folder{folder.path + u'/' + name, folder.name.isEmpty() ? name : folder.name + u'/' + name, folder.depth + 1};
                continue;
            }
            const auto kind = shelf::kindOf(name);
            const qint64 date = file.lastModified().toMSecsSinceEpoch();
            if (kind == shelf::Kind::Film && qAbs(QDateTime::currentMSecsSinceEpoch() - date) < 20'000)
                found.young = true;
            // Programmers name something else ".ts", and what is tiny is no film.
            if (kind == shelf::Kind::Nothing || (kind == shelf::Kind::Film && file.size() < (name.endsWith(".ts"_L1, Qt::CaseInsensitive) ? 5'000'000 : 4000)))
                continue;
            films |= kind != shelf::Kind::Picture;
            const QDateTime born = file.birthTime();
            files << File{.path = folder.path + u'/' + name, .folder = folder.name, .size = file.size(), .date = date, .came = born.isValid() ? born.toMSecsSinceEpoch() : 0};
        }
        // A folder of photos has no covers, and there can be thousands. That of a series can have its
        // cover and nothing else, as the episodes are in the folders of the seasons.
        if (!films)
            files.removeIf([](const File &file) { return !shelf::isCover(file.path); });
        for (File &file : files) {
            if (shelf::kindOf(file.path.section(u'/', -1)) != shelf::Kind::Notes || file.size > 1'000'000)
                continue;
            if (const File *old = before.value(file.path); old && old->size == file.size && old->date == file.date)
                file.notes = old->notes;
            else if (QFile notes(root + file.path); !stop && notes.open(QIODevice::ReadOnly))
                file.notes = shelf::notesIn(notes.read(1'000'000));
        }
        found.files << files;
        if (sofar && since.elapsed() >= wait) {
            sofar(found);
            wait = since.elapsed() * 2; // Making titles of all of them takes longer each time.
        }
    }
    // What a drive gives after it stopped answering looks like empty folders.
    for (const QString &top : tops)
        if (!root.isEmpty() && !QFileInfo(root + top).isDir())
            found.whole = false;
    return found;
}

QByteArray pack(const QString &place, const QList<File> &files)
{
    QJsonArray all;
    for (const File &file : files) {
        QJsonArray one{file.path, file.folder, double(file.size), double(file.date)};
        if (const Notes &n = file.notes; n != Notes())
            one << QJsonArray{int(n.about), n.title, n.sort, n.plot, n.year, n.season, n.episode};
        all << one;
    }
    return qCompress(QJsonDocument(QJsonObject{{u"form"_s, 1}, {u"place"_s, place}, {u"files"_s, all}}).toJson(QJsonDocument::Compact));
}

QList<File> unpack(const QString &place, const QByteArray &bytes)
{
    // qUncompress believes the size that is written at the beginning.
    if (bytes.size() < 5 || quint8(bytes[0]) > 0x0f)
        return {};
    const auto all = QJsonDocument::fromJson(qUncompress(bytes)).object();
    if (all[u"form"].toInt() != 1 || all[u"place"].toString() != place)
        return {};
    QList<File> files;
    const auto list = all[u"files"].toArray();
    for (const auto &value : list) {
        const QJsonArray one = value.toArray(), n = one[4].toArray();
        if (!one[0].toString().startsWith(u'/'))
            continue;
        File file{one[0].toString(), one[1].toString(), qint64(one[2].toDouble()), qint64(one[3].toDouble())};
        if (n.size() == 7)
            file.notes = {Notes::About(qBound(0, n[0].toInt(), 3)), n[1].toString(), n[2].toString(), n[3].toString(), n[4].toInt(), n[5].toInt(-1), n[6].toInt(-1)};
        files << file;
    }
    return files;
}

}
