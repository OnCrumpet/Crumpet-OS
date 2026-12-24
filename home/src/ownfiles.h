// People can change the interface: their files go before ours.
#pragma once
#include <QDir>
#include <QDirIterator>
#include <QStandardPaths>

/// A folder that looks like `ours`, in which each file that is also in `theirs` is theirs, and what
/// is only in `theirs` is there as well. It is made of links, anew at every start. Empty if that
/// cannot be done. (Sending QML from one file to the other is not enough: a file of theirs would
/// look for its neighbours beside itself.)
inline QString withOwnFiles(const QString &ours, const QString &theirs)
{
    const QString whole = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + QStringLiteral("/crumpet-home-files");
    QDir(whole).removeRecursively();
    for (const QString &from : {theirs, ours}) {
        QDirIterator files(from, QDir::Files, QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
        while (files.hasNext()) {
            const QString file = files.next(), link = whole + file.mid(from.size());
            // Which files are what is ours to say, or an old copy hides a new file.
            if (QFile::exists(link) || (from == theirs && file.endsWith(QLatin1String("/qmldir"))))
                continue;
            if (!QDir().mkpath(QFileInfo(link).path()) || !QFile::link(file, link))
                return {};
        }
    }
    return whole;
}
