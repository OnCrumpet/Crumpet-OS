// The apps that are open: which they are, going to one, closing one, and a picture of each.
#pragma once
#include <QObject>
#include <QPointer>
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
    explicit Windows(Apps *apps, QObject *parent = nullptr);
    void setHome(QWindow *home) { m_homeWindow = home; }
    bool atHome() const;
    bool works() const { return m_manager; }

    /// Closes every window of another app than these, now and when one opens. Or no longer.
    void hold(bool on, const QStringList &apps);

    Q_INVOKABLE void goHome();
    Q_INVOKABLE void goTo(const QString &window);
    Q_INVOKABLE void close(const QString &window);
    /// Takes a new picture of a window. It is in `open` a moment later.
    Q_INVOKABLE void look(const QString &window) { takePicture(window); }
    /// The window of an app, or an empty text.
    Q_INVOKABLE QString windowOf(const QString &app) const;
Q_SIGNALS:
    void changed();
    /// Home came back in front, because an app closed or the person asked.
    void cameHome();
    /// It is of an app that a child may not open.
    void refused(const QString &name);

private:
    struct Open {
        QPointer<KWayland::Client::PlasmaWindow> window;
        QString id, app;
        int picture = 0;
        quint32 pid = 0;
        bool refused = false;
        QString from{}; // The window of another app that led to it, as Photos leads to Phone as remote.
    };
    void added(KWayland::Client::PlasmaWindow *window);
    void removed(const QString &id);
    void activated();
    void update();
    void takePicture(const QString &id);
    bool may(const Open &open) const;
    void refuse(const QString &id);
    void endRunner();
    Open *find(const QString &id);
    Apps *m_apps;
    QPointer<QWindow> m_homeWindow;
    KWayland::Client::PlasmaWindowManagement *m_manager = nullptr;
    QPointer<KWayland::Client::PlasmaWindow> m_home;
    QList<Open> m_all;
    QVariantList m_open;
    QString m_front;
    QString m_going; // Chosen here by the person, so what was in front did not lead there.
    QStringList m_may;
    bool m_held = false;
    bool m_closed = false; // What was in front, by itself, so home comes.
};
