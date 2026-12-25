// The apps on this device, in the groups the home screen shows, and starting them.
#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QSettings>
#include <QTimer>
#include <QVariantList>
#include <KService>

class Apps : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList home MEMBER m_home NOTIFY changed)
    Q_PROPERTY(QVariantList others MEMBER m_others NOTIFY changed)
    Q_PROPERTY(QVariantList tools MEMBER m_tools NOTIFY changed)
    /// What a child may open, while one is there. The other lists are empty then.
    Q_PROPERTY(QVariantList allowed MEMBER m_allowed NOTIFY changed)
    /// Apps that a grown-up said yes to and that are not here yet: "comes", or "failed".
    Q_PROPERTY(QVariantMap coming READ coming NOTIFY comingChanged)
    /// Whether this device can add apps from Flathub.
    Q_PROPERTY(bool canAdd READ canAdd CONSTANT)
    /// The app being started, until it has a window.
    Q_PROPERTY(QVariantMap starting READ starting NOTIFY startingChanged)
public:
    explicit Apps(QObject *parent = nullptr);
    QVariantMap starting() const { return m_starting; }
    QVariantMap coming() const;
    bool canAdd() const;
    Q_INVOKABLE bool has(const QString &id) const { return m_ids.contains(id); }
    /// Adds the app from Flathub, for everyone on this device. came() or couldNotAdd() says how it went.
    /// While a child is there, only what a grown-up gave that child.
    Q_INVOKABLE void add(const QString &id);
    /// Nobody wants it any more.
    Q_INVOKABLE void giveUp(const QString &id);
    /// How Crumpet Browser's parental lock is set: "", "settings", or "home" when only the sites on its first page open.
    Q_INVOKABLE QString browserLock() const;
    /// Takes away what the games kept for this child.
    Q_INVOKABLE void forget(const QString &child);
    QVariantMap about(const QString &id) const;
    /// The entry a window belongs to, or an empty text.
    QString entryFor(const QString &windowName) const;
    /// The app that was starting is there, or there is no use in waiting for it.
    Q_INVOKABLE void arrived();
    /// An app is starting, and no window of it was in front yet.
    bool waits() const { return !m_starting.isEmpty() && !m_arrives.isActive(); }
    /// The person does not want to wait for it. It opens behind the home screen then.
    Q_INVOKABLE void leave();
    /// Whether this app was left while it started, a short time ago. Without a name: whether any was.
    bool wasLeft(const QString &id) const;
    /// The person went to it after all.
    void forgiveLeft() { m_left.clear(); }
    /// Only `ids` can be started from now on, or everything again. `child` and `name` are of the child who is there.
    void hold(bool on, const QStringList &ids, const QString &child = {}, const QString &name = {});
    /// Every app that a child could be given: not Crumpet Market, which adds others, nor what lets phones in.
    Q_INVOKABLE QVariantList forChildren() const;
    /// It is about to be there. The page that says so stays under it for a moment, since a slow
    /// device shows a window long before the app has drawn anything in it.
    void arrives(int milliseconds);
    /// Its window closed. True when it is still starting and another may come: some show a small one first.
    bool mayComeBack();
    /// Their names, in the language the device has now.
    void readAgain() { m_otherLanguage = true; read(); }
    static KService::Ptr service(const QString &id);

    Q_INVOKABLE void start(const QString &id);
    /// Opens the address in this app, also when that is open already.
    Q_INVOKABLE void startWith(const QString &id, const QString &address);
    /// Opens the app's page in Crumpet Market.
    Q_INVOKABLE void showInMarket(const QString &id);
    /// The picture of an app that is not installed, from the list of apps that Flatpak keeps here
    /// for its own use, or an empty text. Nothing is fetched for it.
    Q_INVOKABLE QString pictureOf(const QString &id) const;
    Q_INVOKABLE void move(const QString &id, int by);
    Q_INVOKABLE void addToHome(const QString &id);
    Q_INVOKABLE void removeFromHome(const QString &id);
    /// Takes the app off this device. gone() or couldNotRemove() says how it went.
    Q_INVOKABLE void uninstall(const QString &id);
    /// The names of what goes along with it: an office suite is one app with an entry for each program.
    Q_INVOKABLE QStringList goesAlong(const QString &id) const;
Q_SIGNALS:
    void changed();
    void startingChanged();
    void comingChanged();
    void came(const QString &id);
    void couldNotAdd(const QString &id);
    /// Without a reason: it may still be on its way.
    void couldNotStart(const QString &name, const QString &why);
    /// It was taken off this device. `asked`: from here, and not in Crumpet Market or the browser.
    void gone(const QString &id, const QString &name, bool asked);
    void couldNotRemove(const QString &id, const QString &name);

private:
    void read();
    void save(const QStringList &row);
    void begin(const QString &id, const QList<QUrl> &urls = {});
    void run(const KService::Ptr &service, const QList<QUrl> &urls = {});
    void addNext();
    void notAdded(const QString &id);
    QStringList siblings(const QString &id) const;
    void lookForGone(const QStringList &before);
    void stays(const QString &id, int removal);
    QSettings m_settings;
    QVariantList m_home, m_others, m_tools, m_allowed;
    QVariantMap m_starting;
    QStringList m_ids, m_row, m_removed, m_may, m_offered;
    bool m_held = false;
    bool runs() const;
    qint64 m_process = 0; // of the app that is starting
    bool m_otherLanguage = false;
    QHash<QString, QString> m_classes;
    QTimer m_waited, m_arrives, m_ends, m_lookAgain, m_added;
    QSet<QString> m_iconless; // those whose icon was not there at first
    // To be added, in this order; of those the ones that could not be, and the ones whose entry is awaited.
    QStringList m_coming, m_failed, m_arriving;
    QProcess *m_adds = nullptr;
    QString m_adding, m_child, m_childName;
    int m_looks = 0;
    int m_waits = 0;
    int m_begins = 0; // counts them, so that a late answer is not taken for another app's
    struct Leaving { QString name; int removal = 0; };
    QHash<QString, Leaving> m_leaving; // those being taken off
    QHash<QString, QString> m_along;   // other entries of the same app, and which one was asked for
    int m_removals = 0;
    QHash<QString, QElapsedTimer> m_left;
    QHash<QString, QString> m_webNames;
};
