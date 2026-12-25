// Moves a pointer with the arrows of a remote, for apps that only know a mouse, such as Tux Paint.
// KWin does it, as for a mouse. There is only the one button: the other one opens KWin's own menu on
// a window's title, which leads out of a child's apps.
#pragma once
#include "decide.h"
#include <QElapsedTimer>
#include <QObject>
#include <QSet>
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
    /// The arrows move it now.
    Q_PROPERTY(bool on READ on NOTIFY changed)
    /// Its button stays down although OK was let go: whoever draws needs the arrows for that, and most
    /// remotes send one key at a time.
    Q_PROPERTY(bool holds READ holds NOTIFY changed)
    /// Whether KWin lets us.
    Q_PROPERTY(bool able READ able NOTIFY changed)
public:
    explicit Pointer(Keys *keys, QObject *parent = nullptr);
    ~Pointer() override;
    bool on() const { return m_on; }
    void setApp(const QString &app);
    bool holds() const { return m_grip.stays(); }
    bool able() const;
    /// Whether an app gets it: what was chosen for it last, or else whether it is known to need a mouse.
    Q_INVOKABLE bool fits(const QString &app) const;
    Q_INVOKABLE void choose(const QString &app, bool on);
    /// To the middle of the screen, where a new app is looked at first.
    Q_INVOKABLE void toMiddle();
    bool eventFilter(QObject *hand, QEvent *event) override;
Q_SIGNALS:
    void changed();

private:
    class Kwin;
    void decideAgain();
    void press(decide::Grip::Does does);
    void step();
    std::unique_ptr<Kwin> m_kwin;
    Keys *m_keys;
    // Never shown. It is who the borrowed keys and a controller's are sent to.
    QWindow m_hand;
    QTimer m_moves, m_takes;
    QElapsedTimer m_clock;
    qint64 m_last = 0, m_since = 0;
    QSet<int> m_down;
    decide::Grip m_grip;
    QSettings m_choices;
    QString m_app;
    bool m_on = false;
};
