// What each child saved in games: a home folder of their own for each, in which Flatpak keeps it.
// Not in the folder of the home screen, which the repair screen puts aside for a fresh one.
#pragma once
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

namespace saves
{
/// The folder of this child, which may not be there yet. Nothing if this is no child.
QString homeOf(const QString &child);
/// What a game is started with, so that it saves there.
QProcessEnvironment environmentOf(const QString &child, const QString &game);
/// Takes away what this child saved.
void forget(const QString &child);
/// Takes away what stayed of children who are gone, such as after a power cut. Only of those before
/// the last one there is: after a loss of all profiles the numbers start again, and then the saves
/// are for those who are added anew.
void tidy(const QStringList &children);
}
