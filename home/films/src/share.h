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
    QString base() const { return m_base; }
    /// Why it could not be opened the last time was that it needs a name and a password.
    bool wantsPassword() const { return m_wantsPassword; }
    /// Ends it for every program, unless one of them is using a file in it.
    static void letGo(const QString &base);
private:
    void ask();
    void mount();
    void answer(const QString &base, const QString &trouble);
    const std::unique_ptr<Network> &m_network;
    const QString m_address;
    QString m_base;
    QList<std::function<void(const QString &, const QString &)>> m_waiting;
    bool m_wantsPassword = false;
};
