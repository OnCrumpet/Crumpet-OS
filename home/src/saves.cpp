#include "saves.h"
#include "decide.h"
#include <QDebug>
#include <QDir>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace saves
{
static QString data()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
}

static QString place()
{
    return data() + u"/crumpet-children/"_s;
}

QString homeOf(const QString &child)
{
    return decide::isChild(child) ? place() + child : QString();
}

QProcessEnvironment environmentOf(const QString &child, const QString &game)
{
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(u"HOME"_s, homeOf(child));
    // Or Flatpak would not find what a grown-up forbade this game, and it could do more for a child.
    if (!environment.contains(u"FLATPAK_USER_DIR"_s))
        environment.insert(u"FLATPAK_USER_DIR"_s, data() + u"/flatpak"_s);
    // It takes this for the name of its first player, who was called "crumpet" for everybody. Not the
    // child's own name: the game tells it to everyone in a race over the network.
    if (game == "net.supertuxkart.SuperTuxKart"_L1)
        environment.insert(u"USER"_s, u"Player"_s);
    return environment;
}

void forget(const QString &child)
{
    const QString home = homeOf(child);
    if (!home.isEmpty() && !QDir(home).removeRecursively())
        qWarning() << "Not everything that" << child << "saved could be deleted";
}

void tidy(const QStringList &children)
{
    int last = 0;
    for (const QString &child : children)
        if (decide::isChild(child))
            last = std::max(last, child.sliced(1).toInt());
    // Not what a link leads to.
    for (const QString &name : QDir(place()).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks))
        if (decide::isChild(name) && !children.contains(name) && name.sliced(1).toInt() < last)
            forget(name);
}
}
