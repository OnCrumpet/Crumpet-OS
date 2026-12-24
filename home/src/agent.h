// Asks for the owner's PIN when an app wants to do something that needs it. polkit decides what
// does, and checks the PIN. What is seen is up to the interface: it answers asked() with answer()
// or cancel(), until ended().
#pragma once
#include <QPointer>
#include <QVariantMap>
#include <polkitqt1-agent-listener.h>
#include <polkitqt1-agent-session.h>

class Agent : public PolkitQt1::Agent::Listener
{
    Q_OBJECT
public:
    explicit Agent(QObject *parent = nullptr);
    Q_INVOKABLE void answer(const QString &pin);
    Q_INVOKABLE void cancel() { cancelAuthentication(); }

    void initiateAuthentication(const QString &action, const QString &message, const QString &icon, const PolkitQt1::Details &details,
                                const QString &cookie, const PolkitQt1::Identity::List &who, PolkitQt1::Agent::AsyncResult *result) override;
    bool initiateAuthenticationFinish() override { return true; }
    void cancelAuthentication() override;
Q_SIGNALS:
    /// `details` is what polkit was told: "unit" and "verb" when it is about a service.
    /// `trouble` says why it asks again.
    void asked(const QString &action, const QString &message, const QVariantMap &details, const QString &trouble);
    void ended();
    /// It needs a password, which nobody has here.
    void couldNot(const QString &message);
private:
    void begin();
    void end();
    QString m_action, m_message, m_cookie, m_trouble;
    QVariantMap m_details;
    PolkitQt1::Identity m_owner;
    PolkitQt1::Agent::AsyncResult *m_result = nullptr;
    QPointer<PolkitQt1::Agent::Session> m_session;
};
