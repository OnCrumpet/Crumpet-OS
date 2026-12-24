// Plays a video, in a program of its own: crumpet-photos-open. It needs FFmpeg, which Arch builds
// under the GPL, and it opens files from anyone. So neither its licence nor a crash in it is ours.
// Its window takes the place of this one while it plays, so there is only one to go back to.
#pragma once
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QQuickWindow>

class Film : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
public:
    using QObject::QObject;
    ~Film() override;
    void setWindow(QQuickWindow *window) { m_window = window; }
    bool playing() const { return m_process; }
    /// Ends it, if one plays.
    Q_INVOKABLE void stop() { done(QStringLiteral("back")); }
    Q_INVOKABLE void play(const QString &path, const QString &title, int turn);
Q_SIGNALS:
    void playingChanged();
    /// How it ended: "end", "back", "next", "previous" or "failed".
    void ended(const QString &how);
private:
    void done(const QString &how);
    QPointer<QQuickWindow> m_window;
    QPointer<QProcess> m_process;
};
