// Where things go, and under which name. Decided without a disk or a network, so that it can be
// tested alone. What the old device should not send at all is decided there, in page/sort.js.
#pragma once
#include <QByteArray>
#include <QList>
#include <QString>
#include <optional>

namespace place {

enum class Shelf { Pictures, Videos, Music, Documents, Downloads, Desktop, Contacts };
/// The words that the page uses for them.
std::optional<Shelf> shelfOf(const QString &word);
QString wordFor(Shelf shelf);
/// The person's own folder for it. Contacts have one that is not for looking at.
QString folderOf(Shelf shelf);
/// Whether things can be put into a folder that exists. Not right into the person's home, or into what
/// is hidden there: programs keep their settings in those places, and some start from there by themselves.
bool isOpen(const QString &folder);

/// A path under one of those folders, made from what the old device calls a file. It cannot lead
/// out of the folder, and what lies right in the folder is not hidden. Nothing if there is no name in it,
/// or if it is longer than a disk can take.
std::optional<QString> safePath(const QString &path);
/// "Letter (2).txt" for `again` 2.
QString another(const QString &name, int again);

/// The contacts in a file from an address book, one by one: KPeople reads only the first of a file.
QList<QByteArray> cards(const QByteArray &file);

}
