// The keys that work whatever app is in front: Home and the volume.
#pragma once
#include "decide.h"
#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QWindow>
#include <functional>

class QAction;

class Keys : public QObject
{
    Q_OBJECT
    /// The clock moves over a dark screen. The next key only ends that.
    Q_PROPERTY(bool resting MEMBER m_resting NOTIFY restingChanged)
    /// Back leads home from the app in front, as that has no use for it.
    Q_PROPERTY(bool backLeaves MEMBER m_backLeaves WRITE setBackLeaves NOTIFY backLeavesChanged)
    /// Back comes here first, as `back`, since the app in front hardly uses it.
    Q_PROPERTY(bool backAsks MEMBER m_backAsks WRITE setBackAsks NOTIFY backAsksChanged)
public:
    explicit Keys(QObject *parent = nullptr);
    void homeButton(bool down);
    void setBackLeaves(bool on);
    void setBackAsks(bool on);
    /// What it was on was unplugged or switched off, and it will never come up.
    void homeButtonGone();
    /// From a remote that has no key for it, by another way.
    Q_INVOKABLE void askHome() { say(decide::HomeButton::Pressed); }
    void askMenu() { say(decide::HomeButton::Held); }
    /// Takes the few keys a remote has from whatever app is in front, or gives them back. The
    /// digits only where a PIN is asked for: anywhere else an app may use them.
    Q_INVOKABLE void take(QWindow *menu, bool digits = false);
    /// Takes only the arrows and OK, for the pointer. Back stays the app's.
    void steer(QWindow *hand);
    /// Who has them, or nobody.
    QWindow *whose() const { return m_whose; }
    void watch(QObject *window) { window->installEventFilter(this); }
    /// For how long the key that just came up was down, by the clock of what sent it and not by when
    /// this program got to read it. -1 where nothing tells.
    Q_INVOKABLE int wasDownFor(int key) const { return key == m_downKey ? m_downFor : -1; }
    bool eventFilter(QObject *window, QEvent *event) override;
Q_SIGNALS:
    void restingChanged();
    void backLeavesChanged();
    void backAsksChanged();
    void back();
    /// Someone is there.
    void touched();
    void home();
    void menu();
    void taken(QWindow *menu);
    /// A key of a remote or a keyboard, and not one that a controller was turned into.
    void typed();
    void pressed(Qt::Key key, bool down);
    void volume(int by);
    void mute();

private:
    void add(const QString &name, const QString &label, const QList<QKeySequence> &keys, const std::function<void(bool)> &does);
    bool wake();
    void borrowBack(bool before);
    void say(decide::HomeButton::Said said);
    void lend(QWindow *whose, const std::function<bool(int key)> &which);
    QPointer<QWindow> m_whose;
    QList<QAction *> m_takes;
    QAction *m_back;
    decide::HomeButton m_button;
    QElapsedTimer m_clock;
    QTimer m_still;
    quint64 m_downAt = 0;
    int m_downKey = 0, m_downFor = -1;
    bool m_resting = false, m_backLeaves = false, m_backAsks = false, m_backLent = false;
};
