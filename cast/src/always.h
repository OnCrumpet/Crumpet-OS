// Whether the TV is ready all the time, or only while its page is open.
#pragma once
#include <QDir>
#include <QFileInfo>
#include <QObject>

/// The session looks at the file "always" too (session/crumpet-cast.service).
class Always : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed)
    /// Nobody has chosen yet, so the page asks once when it is closed. A child is not asked.
    Q_PROPERTY(bool open READ open NOTIFY changed)
public:
    explicit Always(const QString &folder) : m_file(folder + QStringLiteral("/always")), m_chosen(folder + QStringLiteral("/chosen")) { }
    bool on() const { return QFile::exists(m_file); }
    bool open() const { return !m_child && !on() && !QFile::exists(m_chosen); }
    void setOn(bool on)
    {
        write(m_chosen);
        if (on)
            write(m_file);
        else
            QFile::remove(m_file);
        Q_EMIT changed();
    }
    void setChild(bool child)
    {
        m_child = child;
        Q_EMIT changed();
    }
Q_SIGNALS:
    void changed();

private:
    static void write(const QString &name)
    {
        QDir().mkpath(QFileInfo(name).path());
        QFile file(name);
        if (!file.open(QFile::WriteOnly))
            qWarning("%s: %s", qPrintable(name), qPrintable(file.errorString()));
    }
    const QString m_file, m_chosen;
    bool m_child = true; ///< until it is known
};
