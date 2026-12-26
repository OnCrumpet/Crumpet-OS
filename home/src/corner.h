// The small second picture: one app that is open goes on in a corner, over the film or the game. It is
// the app's own window, only small, so whatever an app shows can be there. What is decided is here;
// session/kwin-script gives the window its size and place, since KWin lets nobody else do that.
//   ring()            -> KWin's script is told that something changed
//   Place() -> s      it asks what: which window, and in which corner, as JSON
//   Placed(s, s)      it is there, or the app will not be that small, or it was too slow
// Crumpet Browser has one window for all websites, and can show one of them small in it, over another:
//   Keeps(s)          it says that it can do that now, that it does, or that it does not any more
// So a website stays small when another one opens. When somebody leaves that window, it is made small again and
// shows only the small one.
#pragma once
#include "hush.h"
#include <QObject>
#include <QRectF>
#include <QSettings>
#include <QTimer>
#include <QVariantMap>
#include <functional>

class Apps;
class Playing;
class Windows;

class Corner : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.oncrumpet.home.corner")
    /// { window, id, name, icon }, or empty.
    Q_PROPERTY(QVariantMap now READ now NOTIFY changed)
    /// It is heard, together with the large one.
    Q_PROPERTY(bool heard READ heard WRITE setHeard NOTIFY changed)
    Q_PROPERTY(QRectF atHome READ atHome WRITE setAtHome NOTIFY atHomeChanged)
public:
    /// `grown` says whether a grown-up has the device: a child's apps and time are counted by what is in front.
    Corner(Windows *windows, Apps *apps, Playing *playing, std::function<bool()> grown, QObject *parent = nullptr);
    void open();
    QVariantMap now() const;
    bool heard() const { return m_heard; }
    void setHeard(bool heard);
    /// This window becomes the small one. What was small before is as large as any other again.
    Q_INVOKABLE void begin(const QString &window);
    /// The small one becomes the large one, and what was in front the small one, if anything was.
    Q_INVOKABLE void swap();
    /// To the next corner.
    Q_INVOKABLE void move();
    /// The large window has a small picture of its own in it, which only its app can steer.
    Q_PROPERTY(bool within READ within NOTIFY changed)
    bool within() const { return !m_keeper.isEmpty() && m_window.isEmpty() && m_keeperLarge; }
    /// Its app shows what can be done with that.
    Q_INVOKABLE void steer();
    /// Not every app can go on small.
    Q_INVOKABLE bool may(const QString &window) const;
    /// Closes the app.
    Q_INVOKABLE void close();
    /// The TV is off: nothing goes on by itself.
    void rest();
    /// Where the home screen, the settings or the keyboard have room for it, as parts of the screen, while one sees them.
    /// Empty: its corner.
    QRectF atHome() const { return m_atHome; }
    void setAtHome(const QRectF &place);
    /// Opens what would end it, see wouldEnd().
    Q_INVOKABLE void goAhead();
    /// Nothing is small any more, since somebody else has the device or may get it. What was stays open behind
    /// the others, and silent until back().
    Q_INVOKABLE void end();
    /// Somebody has it again. A grown-up hears again what was silent.
    Q_INVOKABLE void back();
    /// The four, in the order in which move() goes through them.
    static QString after(const QString &spot);
Q_SIGNALS:
    void changed();
    /// What was in front is small now, so there is room for something else.
    void room(const QString &name);
    void atHomeChanged();
    /// `name` opens in the window that is small now. It waits for goAhead().
    void wouldEnd(const QString &name, const QString &small);
    /// This app cannot be that small.
    void refused(const QString &name);
    /// It takes a while.
    void slow(const QString &name);
    /// Nobody waits any more, whatever came of it.
    void waited();
    /// It did not get there in time, and nobody knows whether it can. Slow devices need longer.
    void late(const QString &name);
public Q_SLOTS:
    Q_SCRIPTABLE QString Place() const;
    Q_SCRIPTABLE void Placed(const QString &window, const QString &how); // "small", "cannot" or "late"
    Q_SCRIPTABLE void Keeps(const QString &what); // "can", "keeps" or "none"

private:
    void become(const QString &window);
    void ring();
    void enlarge();
    void settle();
    void release();
    void keeper();
    Windows *m_windows;
    Apps *m_apps;
    Playing *m_playing;
    const std::function<bool()> m_grown;
    Hush m_hush;
    QSettings m_settings;
    QString m_window;
    QRectF m_atHome;
    QString m_name; // what it was called, for when it has gone
    Whose m_silent; // what end() put away
    bool m_heardBefore = false; // of the one that was small before
    bool m_nobody = false; // has the TV
    QString m_keeper; // the window that has a small picture of its own in it, or had when it became small itself
    QString m_enlarged; // the one that was small last
    bool m_keeperLarge = false; // it has the front
    bool m_mayKeep = false; // what is small stays when another website opens
    QString m_large; // to go on beside the small one, until somebody leaves it
    bool m_there = false; // it has the front
    QString m_then; // the window to go to once the small one is there
    bool m_leaves = false; // the small one was in front, which leads home unless m_then says more
    bool m_goesOn = false; // it is to play, whatever it did when it lost the front
    bool m_thenGoesOn = false; // so is the one that was small before, and becomes large
    bool m_frontGoesOn = false; // so is the large one: one that is woken has the keys for a moment
    bool m_waits = false; // for KWin
    bool m_heard = false;
    QTimer m_late;
    QTimer m_slow;
};
