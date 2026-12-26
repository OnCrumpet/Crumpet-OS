#include "casting.h"
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

Casting::Casting(bool now, QObject *parent)
    : QObject(parent)
    , m_now(now)
    , m_able(!QStandardPaths::findExecutable(u"crumpet-cast"_s).isEmpty())
    , m_folder(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-cast"_s)
{
    if (!m_able)
        return;
    // It can be changed in the app as well.
    QDir().mkpath(m_folder);
    m_watcher.addPath(m_folder);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Casting::changed);
}

bool Casting::on() const
{
    return QFile::exists(m_folder + u"/always"_s);
}

bool Casting::choose(bool on)
{
    QDir().mkpath(m_folder);
    const auto write = [this](const QString &name) { return QFile(m_folder + name).open(QIODevice::WriteOnly); };
    if (on) {
        // Then the app has nothing left to ask.
        if (write(u"/chosen"_s) && write(u"/always"_s) && m_now)
            QProcess::startDetached(u"systemctl"_s, {u"--user"_s, u"--no-block"_s, u"start"_s, u"crumpet-cast.service"_s});
    } else {
        QFile::remove(m_folder + u"/always"_s);
    }
    Q_EMIT changed();
    return this->on() == on;
}
