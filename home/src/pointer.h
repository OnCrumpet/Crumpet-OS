// Moves a pointer with the arrows of a remote, for apps that only know a mouse, such as Tux Paint.
// KWin does it, as for a mouse. There is only the one button: the other one opens KWin's own menu on
// a window's title, which leads out of a child's apps.
#pragma once
#include "decide.h"
#include <QElapsedTimer>
#include <QObject>
#include <QSettings>
#include <QTimer>
#include <QWindow>
#include <memory>

class Keys;

class Pointer : public QObject
{
    Q_OBJECT
    /// The app that the person looks at, with nothing over it, or an empty text.
    Q_PROPERTY(QString app MEMBER m_app WRITE setApp NOTIFY changed)
    /// Its window. Nothing stays held from one to the next.
    Q_PROPERTY(QString window MEMBER m_window WRITE setWindow NOTIFY changed)
    /// The arrows move it now.
    Q_PROPERTY(bool on READ on NOTIFY changed)
    /// Its button stays down although OK was let go: whoever draws needs the arrows for that, and most
    /// remotes send one key at a time.
    Q_PROPERTY(bool holds READ holds NOTIFY changed)
    /// It moves in an app that does not know the key Back.
    Q_PROPERTY(bool backUnknown READ backUnknown NOTIFY changed)
    /// Whether KWin lets us.
    Q_PROPERTY(bool able READ able NOTIFY changed)
public:
    explicit Pointer(Keys *keys, QObject *parent = nullptr);
    ~Pointer() override;
    bool on() const { return m_on; }
    bool backUnknown() const;
    void setApp(const QString &app);
    void setWindow(const QString &window);
    bool holds() const { return m_held.stays(); }
    bool able() const;
    /// Whether an app gets it: what was chosen for it last, or else whether it needs a mouse. One that
    /// was made for a desk gets it only where neither a mouse nor a keyboard is.
    Q_INVOKABLE bool fits(const QString &app) const;
    /// A game that may lose the keyboard to the quick menu, and so learns that nobody plays.
    Q_INVOKABLE bool stopsUnderMenu(const QString &app) const;
    /// True once for an app that was made for a desk and does not get it: there is a mouse or a keyboard, or
    /// something that says it is one, as many small remotes do.
    Q_INVOKABLE bool tellsOfIt(const QString &app);
    Q_INVOKABLE void choose(const QString &app, bool on);
    /// To the middle of the screen, where a new app is looked at first.
    Q_INVOKABLE void toMiddle();
    /// To this place, for the magnifier: KWin enlarges what is around it.
    Q_INVOKABLE void put(qreal x, qreal y);
    /// Close to the edge, until the arrows move it: where it rests, a game marks what lies under it.
    Q_INVOKABLE void outOfTheWay();
    /// Presses Escape in the app, which closes a menu or a question there.
    Q_INVOKABLE void escape();
    /// Of what is held. A controller that goes away says nothing about its keys.
    void letGo();
    bool eventFilter(QObject *hand, QEvent *event) override;
Q_SIGNALS:
    /// Back of a controller, in an app that does not know it.
    void back();
    void changed();

private:
    class Kwin;
    void decideAgain();
    void stayInSight(bool on);
    std::unique_ptr<Kwin> m_kwin;
    Keys *m_keys;
    // Never shown. It is who the borrowed keys and a controller's are sent to.
    QWindow m_hand;
    QTimer m_moves, m_takes;
    QElapsedTimer m_clock;
    decide::Hand m_held;
    QSettings m_choices;
    QString m_app, m_window;
    bool m_on = false, m_aside = false;
};
