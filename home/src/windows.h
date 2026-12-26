// The apps that are open: which they are, going to one, closing one, and a picture of each.
#pragma once
#include "whose.h"
#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QVariantList>
#include <QWindow>

class Apps;
namespace KWayland::Client { class PlasmaWindow; class PlasmaWindowManagement; }

class Windows : public QObject
{
    Q_OBJECT
    /// Newest first. Empty where the compositor does not say (then Home still works).
    Q_PROPERTY(QVariantList open MEMBER m_open NOTIFY changed)
    /// The home screen is what the person sees, and no app.
    Q_PROPERTY(bool atHome READ atHome NOTIFY changed)
    /// The window in front, or an empty text at home.
    Q_PROPERTY(QString front MEMBER m_front NOTIFY changed)
    Q_PROPERTY(bool works READ works NOTIFY changed)
public:
    /// `settles`: how long the opening page stays once the window of an app is in front, in
    /// milliseconds. The TV's is under that window and can wait, the phone's covers it.
    explicit Windows(Apps *apps, int settles = 30000, QObject *parent = nullptr);
    void setHome(QWindow *home) { m_homeWindow = home; }
    bool atHome() const;
    bool works() const { return m_manager; }

    /// `who` has the device now, or nobody has said yet. For a child, closes every window of
    /// another app than these, now and when one opens, and what somebody else had open: a film or
    /// a page of a grown-up's is not where a child starts.
    void hold(const QString &who, bool child, const QStringList &apps);

    Q_INVOKABLE void goHome();
    Q_INVOKABLE void goTo(const QString &window);
    Q_INVOKABLE void close(const QString &window);
    /// With all the windows that its app has open now.
    Q_INVOKABLE void closeApp(const QString &window);
    QString front() const { return m_front; }
    /// The small second picture (corner.h), or an empty text. It is never in front, and not in `open`.
    void setSmall(const QString &window);
    /// KWin has made it small. Until then it may have the front for a moment, which nobody asked for.
    void smallCame() { m_smallComes = false; }
    /// { window, id, name, icon }, or empty when there is no such window or it is not for who is here.
    QVariantMap aboutWindow(const QString &window) const;
    Whose whose(const QString &window) const;
    bool isThere(const QString &window) const { return find(window) != nullptr; }
    /// Takes a new picture of a window. It is in `open` a moment later.
    Q_INVOKABLE void look(const QString &window) { takePicture(window); }
    /// The window of an app, or an empty text.
    Q_INVOKABLE QString windowOf(const QString &app) const;
    /// The browser shows a video of this site, and is called so until another site is opened in it from here. Without a name it keeps its own.
    Q_INVOKABLE void callBrowser(const QString &host, const QString &name);
    /// What an app that is no longer on this device left open. `asked`: it was removed from here.
    Q_INVOKABLE void closeRemoved(const QString &app, const QString &name, bool asked);
Q_SIGNALS:
    void changed();
    /// Somebody goes to the small one, so it is to be large.
    void smallWanted();
    /// It closed.
    void smallWent();
    /// Home came back in front, because an app closed or the person asked.
    /// `closed` when that was because the app in front closed.
    void cameHome(bool closed);
    /// It is of an app that a child may not open.
    void refused(const QString &name);
    /// The person closed it, and it is still there a moment later.
    void closing(const QString &name);
    /// Somebody else had it open, and it has not closed: it may be asking whether to save.
    void stillOpen(const QString &name);
    /// Crumpet Market opened an app, which has no window yet.
    void opening(const QString &app);
    /// Its window is there.
    void opened(const QString &app);
    /// It ended before it had one.
    void openedNothing(const QString &app);

private Q_SLOTS:
    void unitCame(const QString &name);
    void unitWent(const QString &name); // or a program with that number

private:
    struct Open {
        QPointer<KWayland::Client::PlasmaWindow> window;
        QString id, app;
        int picture = 0;
        quint32 pid = 0;
        bool refused = false;
        QString whose; // who used it last. Empty is nobody who has the device now
        bool used = false; // it was in front, so whose it is does not have to be guessed
        QString title, titleBefore;
        QElapsedTimer renamed; // when it got its title
        QString from{}; // The window of another app that led to it, as Photos leads to Phone as remote.
        QElapsedTimer since{}; // when the window came
        QElapsedTimer left{}; // when the person went home from it, soon after it came
        QElapsedTimer gone{}; // when its app was removed and it was asked to close
    };
    const int m_settles;
    void added(KWayland::Client::PlasmaWindow *window);
    void removed(const QString &id);
    void activated();
    void update();
    void takePicture(const QString &id);
    bool may(const Open &open) const;
    bool ofOneApp(const Open &one, const Open &other) const;
    bool theirs(const Open &open) const { return open.whose == m_who; }
    void refuse(const QString &id);
    void askToClose(const QString &id, bool say = true);
    void sayWhatStays(const QStringList &asked);
    void belong(Open &open);
    void forgetOpening();
    QString appInFront();
    void opens(const QString &app, const QString &by);
    void lookAtMarket();
    bool wasLeft(const Open &open) const;
    /// Since somebody went home from it soon after it came, or from what its app showed before. -1 if nobody did.
    qint64 leftAgo(const Open &open) const;
    /// Somebody wants it again, or wants it closed: then it may ask something.
    void forgetLeft(const Open &open);
    QString knownAs(const Open &open) const { return open.app.isEmpty() ? appOf(open) : open.app; }
    QString appOf(const Open &open) const;
    QString nameOf(const Open &open) const;
    void endRunner();
    Open *find(const QString &id);
    const Open *find(const QString &id) const { return const_cast<Windows *>(this)->find(id); }
    Apps *m_apps;
    QPointer<QWindow> m_homeWindow;
    KWayland::Client::PlasmaWindowManagement *m_manager = nullptr;
    QPointer<KWayland::Client::PlasmaWindow> m_home;
    QList<Open> m_all;
    QVariantList m_open;
    struct { QString host, name; int sites; } m_site{}; // see callBrowser(). `sites`: Apps::sites() at that time
    /// The app's name, or that of the site in the browser.
    QString shownAs(const Open &open, const QVariantMap &app) const;
    QString m_front;
    QString m_small;
    bool m_smallComes = false;
    bool smallIsCalled(const Open &open);
    QString m_who;
    QString m_next; // Of the app whose window in front just closed, so it follows that.
    QString m_going; // Chosen here by the person, so what was in front did not lead there.
    QStringList m_may;
    QStringList m_begun; // what they started since they have it
    QHash<QString, QString> m_behind; // For the boxes of an app that is being closed: what each is in front of.
    QElapsedTimer m_closingSince;
    QHash<QString, QElapsedTimer> m_leftApps; // Its main window may come only after a start picture.
    QHash<QString, QString> m_opening; // From Market: each app that has no window yet, with its unit or the number of its program.
    QTimer m_looks; // while Market is in front
    QSet<QByteArray> m_ran; // the programs that were in Market's unit then
    qint64 m_since = 0; // when that was, in the kernel's ticks
    bool m_held = false;
    bool m_grown = true; // A grown-up has the device. Not so while nobody has said who has it.
    bool m_closed = false; // What was in front, by itself, so home comes.
};
