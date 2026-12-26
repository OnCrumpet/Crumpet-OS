// Whether phones and computers always find this TV, or only while "Cast to this TV" is open. The app for
// casting keeps that in its own folder (cast/src/always.h) and follows a change made here at once.
#pragma once
#include <QFileSystemWatcher>
#include <QObject>

class Casting : public QObject
{
    Q_OBJECT
    /// This device has the app.
    Q_PROPERTY(bool able MEMBER m_able CONSTANT)
    Q_PROPERTY(bool on READ on NOTIFY changed)
public:
    /// `now`: a yes also starts the app. The first setup leaves that to the session that comes after it.
    explicit Casting(bool now, QObject *parent = nullptr);
    bool on() const;
    /// Whether that could be written down. A no from someone who never said yes leaves nothing behind, so the
    /// app still asks once, after they have used it.
    Q_INVOKABLE bool choose(bool on);
Q_SIGNALS:
    void changed();

private:
    const bool m_now, m_able;
    const QString m_folder;
    QFileSystemWatcher m_watcher;
};
