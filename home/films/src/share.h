// A shared folder of the home network, shown as if it was a folder here. Crumpet Files knows which ones
// there are and their passwords. KDE's kio-fuse shows them, as it does for Files.
#pragma once
#include <QObject>
#include <functional>
#include <memory>

class Network;

class Share : public QObject
{
    Q_OBJECT
public:
    /// NETWORK is where the newest one is kept: Files can add passwords while this app is open.
    Share(const std::unique_ptr<Network> &network, const QString &address, QObject *parent) : QObject(parent), m_network(network), m_address(address) {}
    /// Calls DONE with where it is here, or with "" and why not. At once if it is there already.
    void open(std::function<void(const QString &base, const QString &trouble)> done);
    /// KDE was asked to show it, and there is no answer yet.
    bool mounts() const { return m_mounts; }
    /// Not needed any more. It goes once it has its answer, as KDE shows the folder all the same.
    void retire();
    /// Why it could not be opened the last time was that it needs a name and a password.
    bool wantsPassword() const { return m_wantsPassword; }
    /// What to end to end it for every program: all shared folders are shown in one. fusermount3 -u
    /// does it, and says no while a file in there is in use.
    static QString topOf(const QString &base) { const QString top = base.section(QStringLiteral("/smb/"), 0, 0); return top == base ? QString() : top; }
Q_SIGNALS:
    /// KDE shows it now, to every program, whether anybody here still wants it or not.
    void mounted(const QString &base);
private:
    void ask();
    void mount();
    void answer(const QString &base, const QString &trouble);
    const std::unique_ptr<Network> &m_network;
    const QString m_address;
    QList<std::function<void(const QString &, const QString &)>> m_waiting;
    bool m_wantsPassword = false, m_retired = false, m_mounts = false;
};
