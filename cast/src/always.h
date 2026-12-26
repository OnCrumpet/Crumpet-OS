// Whether the TV is ready all the time, or only while its page is open.
#pragma once
#include "kids.h"
#include <QDir>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QObject>

/// The session looks at the file "always" too (session/crumpet-cast.service).
class Always : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed)
    /// Nobody has chosen yet, so the page asks once when it is closed. A child is not asked.
    Q_PROPERTY(bool open READ open NOTIFY changed)
    /// It was found out since the page was opened. What was known before may be about somebody else.
    Q_PROPERTY(bool looked READ looked NOTIFY changed)
public:
    Always(const QString &folder, Kids *kids) : m_kids(kids), m_file(folder + QStringLiteral("/always")), m_chosen(folder + QStringLiteral("/chosen"))
    {
        // The home screen's settings have this switch too (home/src/casting.h).
        connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Always::changed);
        watch();
    }
    bool on() const { return QFile::exists(m_file); }
    bool open() const { return !m_child && !on() && !QFile::exists(m_chosen); }
    bool looked() const { return m_looked; }
    /// A child may have come since the page was opened, and it is not for a child to say.
    void setOn(bool on)
    {
        m_kids->ask([this, on](bool child) {
            m_child = child || !m_kids->lent().isEmpty();
            if (!m_child) {
                watch();
                write(m_chosen);
                if (on)
                    write(m_file);
                else
                    QFile::remove(m_file);
            }
            Q_EMIT changed();
        });
    }
    /// Finds out who has the TV. Until that is known it counts as a child.
    Q_INVOKABLE void look()
    {
        m_child = true;
        m_looked = false;
        Q_EMIT changed();
        m_kids->ask([this](bool child) {
            m_child = child || !m_kids->lent().isEmpty();
            m_looked = true;
            Q_EMIT changed();
        });
    }
Q_SIGNALS:
    void changed();

private:
    /// With a full storage there may be no folder at first.
    void watch()
    {
        const QString folder = QFileInfo(m_file).path();
        if (QDir().mkpath(folder) && m_watcher.directories().isEmpty())
            m_watcher.addPath(folder);
    }
    static void write(const QString &name)
    {
        QDir().mkpath(QFileInfo(name).path());
        QFile file(name);
        if (!file.open(QFile::WriteOnly))
            qWarning("%s: %s", qPrintable(name), qPrintable(file.errorString()));
    }
    Kids *m_kids;
    const QString m_file, m_chosen;
    QFileSystemWatcher m_watcher;
    bool m_child = true, m_looked = false;
};
