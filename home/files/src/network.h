// Shared folders of the home network (SMB: Windows, Mac, NAS). KIO's own program talks to them, so a
// mistake in that is not one in this app. Passwords are kept away from addresses that are shown.
#pragma once
#include <QHash>
#include <QObject>
#include <QSettings>
#include <QUrl>
#include <QVariantList>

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
    /// The address with the name and password for it, for KIO alone.
    QUrl full(const QString &address) const;
    /// What was typed, as an address, or "" if it cannot be one: "nas", "nas/films", "\\nas\films".
    Q_INVOKABLE QString addressOf(const QString &typed) const;
    /// For everything on this device. KEEP: also after the app was closed.
    Q_INVOKABLE void signIn(const QString &address, const QString &user, const QString &password, bool keep);
    Q_INVOKABLE QString userFor(const QString &address) const;
    /// It could be opened, so it is shown on the first page from now on.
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
    void cannotKeep();
private:
    struct Who { QString user, password; };
    static QString hostOf(const QString &address);
    void unseal();
    QSettings m_settings;
    QHash<QString, Who> m_who;
};
