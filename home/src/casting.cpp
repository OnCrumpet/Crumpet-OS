#include "casting.h"
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

Casting::Casting(Start start, QObject *parent)
    : QObject(parent)
    , m_start(start)
    , m_able(!QStandardPaths::findExecutable(u"crumpet-cast"_s).isEmpty())
    , m_folder(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-cast"_s)
{
    if (!m_able)
        return;
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Casting::changed);
    watch();
}

/// It can be changed in the app as well. With a full storage there may be no folder at first.
void Casting::watch()
{
    if (QDir().mkpath(m_folder) && m_watcher.directories().isEmpty())
        m_watcher.addPath(m_folder);
}

bool Casting::on() const
{
    return QFile::exists(m_folder + u"/always"_s);
}

bool Casting::choose(bool on)
{
    watch();
    const auto write = [this](const QString &name) { return QFile(m_folder + name).open(QIODevice::WriteOnly); };
    if (on) {
        if (write(u"/always"_s)) {
            // The app has nothing left to ask. Only after a yes that was kept.
            write(u"/chosen"_s);
            if (m_start == AtOnce)
                QProcess::startDetached(u"systemctl"_s, {u"--user"_s, u"--no-block"_s, u"start"_s, u"crumpet-cast.service"_s});
        }
    } else {
        QFile::remove(m_folder + u"/always"_s);
    }
    Q_EMIT changed();
    return this->on() == on;
}
