// Shared folders of the home network (SMB: Windows, Mac, NAS). KIO's own program talks to them, so a
// mistake in that is not one in this app. Passwords are kept away from addresses that are shown.
#pragma once
#include <QHash>
#include <QObject>
#include <QSettings>
#include <QUrl>
#include <QVariantList>
#include <functional>

class KJob;
namespace KIO { class Job; }

class Network : public QObject
{
    Q_OBJECT
    /// { path, name, about }: folders that were opened before.
    Q_PROPERTY(QVariantList folders READ folders NOTIFY changed)
public:
    explicit Network(QObject *parent = nullptr);
    QVariantList folders() const;
    /// Calls DONE once it is known where the computer of ADDRESS is. Before anything is opened there.
    void reach(const QString &address, QObject *who, std::function<void()> done);
    /// It did not answer, so it is looked for again the next time.
    void lost(const QString &address) { m_places.remove(hostOf(address)); }
    /// The address for KIO alone: with the name and password for it.
    QUrl full(const QString &address) const;
    /// What was typed, as an address, or "" if it cannot be one: "nas", "nas/films", "\\nas\films".
    Q_INVOKABLE QString addressOf(const QString &typed) const;
    /// For this computer. KEEP: also after the app was closed.
    Q_INVOKABLE void signIn(const QString &address, const QString &user, const QString &password, bool keep);
    Q_INVOKABLE QString userFor(const QString &address) const;
    /// It could be opened, so it is shown on the first page from now on, and its password is kept if
    /// that was asked for. Not before: one that is wrong would stay, with nothing on the screen for it.
    void remember(const QString &address);
    /// Off the first page. The password goes too, once no other folder needs it.
    Q_INVOKABLE void forget(const QString &address);
    /// In words a person can do something with.
    static QString trouble(const KJob *job, const QString &address);
    static bool wantsPassword(const KJob *job);
    /// Nobody can answer a window with a password field with a remote. This app asks itself.
    static void quietly(KIO::Job *job);
Q_SIGNALS:
    void changed();
    /// A shared folder could be opened.
    void answered(const QString &share);
    void forgotten();
    void cannotKeep();
private:
    struct Who { QString user, password; bool keep = false; };
    static QString hostOf(const QString &address);
    void unseal();
    void seal(bool forgets = false);
    QSettings m_settings;
    QHash<QString, Who> m_who;
    QHash<QString, Who> m_kept; // As they are in the file.
    bool m_unsealed = false;
    QHash<QString, QString> m_places;
};
