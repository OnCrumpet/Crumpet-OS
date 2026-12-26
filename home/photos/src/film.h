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
    /// START is where it begins, in milliseconds. APP is the desktop id of the program that plays it,
    /// for the home screen, when that is not Crumpet Photos. AROUND says what there is besides this one:
    /// "both", "next", "previous" or "none". A key for one that is not there does nothing then.
    Q_INVOKABLE void play(const QString &path, const QString &title, int turn, qint64 start = 0, const QString &app = {}, const QString &around = QStringLiteral("both"));
Q_SIGNALS:
    void playingChanged();
    /// How far it is, in milliseconds: every ten seconds, and once more before it ends by itself or
    /// by a key. Not after stop().
    void reached(qint64 place, qint64 duration);
    /// How it ended: "end", "back", "next", "previous" or "failed".
    void ended(const QString &how);
private:
    void done(const QString &how);
    QPointer<QQuickWindow> m_window;
    QPointer<QProcess> m_process;
};
