// What the places are called, in the person's language and not as they are on the disk.
#pragma once
#include "disk.h"
#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>
#include <QUrl>

namespace names {

inline QString tr(const char *text) { return QCoreApplication::translate("", text); }

inline bool isNet(const QString &address) { return address.startsWith(QLatin1String("smb:")); }
inline const QString bin = QStringLiteral("bin:");

struct Known { QStandardPaths::StandardLocation where; QString name, sign; };
/// The folders every device has.
inline QList<Known> known()
{
    return {{QStandardPaths::DownloadLocation, tr("Downloads"), QStringLiteral("down")},
        {QStandardPaths::PicturesLocation, tr("Pictures"), QStringLiteral("photos")},
        {QStandardPaths::MoviesLocation, tr("Videos"), QStringLiteral("film")},
        {QStandardPaths::MusicLocation, tr("Music"), QStringLiteral("music")},
        {QStandardPaths::DocumentsLocation, tr("Documents"), QStringLiteral("file")}};
}
inline QString home() { return QDir::homePath(); }
/// "" for a folder that has no name of ours.
inline QString own(const QString &path)
{
    if (path == home())
        return tr("All files");
    if (path == bin)
        return tr("Recently deleted");
    for (const Known &one : known())
        if (QStandardPaths::writableLocation(one.where) == path)
            return one.name;
    return {};
}
inline QString of(const QString &address)
{
    if (const QString name = own(address); !name.isEmpty())
        return name;
    if (!isNet(address))
        return QFileInfo(address).fileName();
    const QUrl url(address);
    if (const QString name = url.adjusted(QUrl::StripTrailingSlash).fileName(); !name.isEmpty())
        return name;
    const QString host = url.host();
    if (host.isEmpty())
        return tr("Home network");
    // Numbers stay whole. Of a name only the first part is for people.
    return host.contains(QLatin1Char(':')) || (host.back().isDigit() && host.contains(QLatin1Char('.'))) ? host : host.section(QLatin1Char('.'), 0, 0).toUpper();
}

}
