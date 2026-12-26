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
    /// When a yes starts the app. In the first setup it is the session after it that does.
    enum Start { AtOnce, WithTheSession };
    explicit Casting(Start start, QObject *parent = nullptr);
    bool on() const;
    /// Whether that could be written down. A no from someone who never said yes leaves nothing behind, so the
    /// app still asks once, after they have used it.
    Q_INVOKABLE bool choose(bool on);
Q_SIGNALS:
    void changed();

private:
    void watch();
    const Start m_start;
    const bool m_able;
    const QString m_folder;
    QFileSystemWatcher m_watcher;
};
