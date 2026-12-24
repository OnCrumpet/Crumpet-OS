// Game controllers. Their Home button works in every app. The rest of the controller moves
// through the home screen as a remote does, but only while the home screen is in front or its
// menu is open: in an app, the controller is the app's. Programs hear a controller whether or not
// they are in front, so while it is ours, it is taken away from them.
#pragma once
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QWindow>

class Pads : public QObject
{
    Q_OBJECT
public:
    /// An app only listens along. If it TAKES the controller away from others as the home screen
    /// does, that would not hear its Home button any more.
    explicit Pads(bool takes = true, QObject *parent = nullptr);
    /// A key for the menu while it is open, else for the home screen if it is in front. Held, a
    /// direction repeats.
    void send(Qt::Key key, bool down);
    /// The menu is open over an app, which goes on running: until it closes, the app is not to
    /// hear the controller.
    void setMenu(QWindow *menu);
Q_SIGNALS:
    void homeButton(bool down);
    void homeButtonGone();

private:
    struct Pad;
    void look();
    void read(const QString &path);
    void settleWhose(Pad *pad);
    void settleAll();
    void lean(int &was, int now, Qt::Key less, Qt::Key more);
    bool m_takes;
    QHash<QString, Pad *> m_pads;
    QTimer m_repeat;
    QPointer<QWindow> m_menu;
    Qt::Key m_held = Qt::Key_unknown;
};
