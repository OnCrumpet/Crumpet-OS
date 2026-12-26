// Game controllers. Their Home button works in every app. The rest of the controller moves
// through the home screen as a remote does, but only while the home screen is in front or its
// menu is open: in an app, the controller is the app's. Programs hear a controller whether or not
// they are in front, so while it is ours, it is taken away from them.
#pragma once
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>
#include <QWindow>

class Pads : public QObject
{
    Q_OBJECT
    /// What is printed on the buttons of the controller that was used last: { ok, back, more,
    /// home }. Empty when it was a remote or a keyboard, or a controller nobody here knows.
    Q_PROPERTY(QVariantMap buttons MEMBER m_buttons NOTIFY buttonsChanged)
public:
    /// An app only listens along. If it TAKES the controller away from others as the home screen
    /// does, that would not hear its Home button any more.
    explicit Pads(bool takes = true, QObject *parent = nullptr);
    /// A key for the menu while it is open, else for the home screen if it is in front. Held, a
    /// direction repeats. `at`: when it happened, in milliseconds, if that is known.
    void send(Qt::Key key, bool down, quint64 at = 0);
    /// The menu is open over an app, which goes on running: until it closes, the app is not to
    /// hear the controller.
    void setMenu(QWindow *menu);
    /// Keeps which controller was used last, from the first setup to the home screen and over a restart.
    /// Whoever holds it then reads its buttons before pressing one.
    void remember();
    /// Something else was used, so the words are a remote's again.
    void putDown();
Q_SIGNALS:
    void homeButton(bool down);
    void homeButtonGone();
    void unplugged();
    /// One came while this runs, with a cable or without. `buttons` as above, for this one.
    void plugged(const QString &name, const QVariantMap &buttons);
    void buttonsChanged();

private:
    struct Pad;
    void look();
    void read(const QString &path);
    void settleWhose(Pad *pad);
    void settleAll();
    void takeUp(const Pad &pad);
    void takeUpLast();
    void nowLast(const QString &which);
    void sayRemote();
    void lean(int &was, int now, Qt::Key less, Qt::Key more, quint64 at);
    bool m_takes;
    QHash<QString, Pad *> m_pads;
    QTimer m_repeat;
    QPointer<QWindow> m_menu;
    QVariantMap m_buttons;
    QString m_last; // which one that was: "maker:model"
    bool m_remembers = false;
    bool m_started = false; // what was there at the start is no news
    Qt::Key m_held = Qt::Key_unknown;
    bool m_sure = false;
};
