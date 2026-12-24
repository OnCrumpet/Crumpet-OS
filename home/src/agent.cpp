#include "agent.h"
#include <QCoreApplication>
#include <QDebug>
#include <QRegularExpression>
#include <polkitqt1-details.h>
#include <polkitqt1-subject.h>
#include <utility>

using namespace Qt::StringLiterals;

Agent::Agent(QObject *parent) : Listener(parent)
{
    if (!registerListener(PolkitQt1::UnixSessionSubject(QCoreApplication::applicationPid()), u"/io/github/oncrumpet/Agent"_s))
        qWarning("Nobody can be asked for the owner's PIN: polkit did not accept this program");
}

void Agent::initiateAuthentication(const QString &action, const QString &message, const QString &, const PolkitQt1::Details &details,
                                   const QString &cookie, const PolkitQt1::Identity::List &who, PolkitQt1::Agent::AsyncResult *result)
{
    PolkitQt1::Identity owner;
    for (const auto &one : who)
        if (one.toString() == "unix-user:crumpet-owner"_L1)
            owner = one;
    // polkit 127 keeps the service to itself. systemd's question has its name, in any language.
    static const QRegularExpression service(u"[\\w@:.\\\\-]+\\.service"_s);
    const QString unit = details.keys().contains(u"unit"_s) ? details.lookup(u"unit"_s) : service.match(message).captured();
    const auto question = question::of(action, message, unit);
    // One question at a time, and only one that can be answered.
    if (m_result || !owner.isValid() || question.title.isEmpty()) {
        if (!owner.isValid())
            Q_EMIT couldNot(message);
        else if (question.title.isEmpty())
            refuse(tr("Something asked to change the system and did not say clearly what. It was refused."));
        else
            refuse(tr("Something else needed the PIN at the same time and was refused: %1").arg(question.title));
        result->setError(u"Not asked"_s);
        result->setCompleted();
        return;
    }
    m_question = question;
    m_cookie = cookie;
    m_owner = owner;
    m_result = result;
    m_trouble.clear();
    m_shown = false;
    begin();
}

void Agent::refuse(const QString &why)
{
    // The question that is about to be shown would wipe it away.
    if (m_result && !m_shown)
        m_refused = why;
    else
        Q_EMIT refused(why);
}

void Agent::begin()
{
    using PolkitQt1::Agent::Session;
    m_session = new Session(m_owner, m_cookie, nullptr, this);
    connect(m_session, &Session::request, this, [this] {
        Q_EMIT asked(m_question.title, m_question.text, m_trouble);
        m_shown = true;
        if (const QString why = std::exchange(m_refused, {}); !why.isEmpty())
            Q_EMIT refused(why);
    });
    const auto says = [this](const QString &text) { m_trouble = text.trimmed(); };
    connect(m_session, &Session::showError, this, says);
    connect(m_session, &Session::showInfo, this, says);
    connect(m_session, &Session::completed, this, [this, now = m_session.data()](bool right) {
        now->deleteLater();
        if (now != m_session)
            return;
        m_session = nullptr;
        // One session has one try. polkit takes as many sessions as are needed.
        if (right)
            end();
        else {
            if (m_trouble.isEmpty())
                m_trouble = tr("That is not the PIN.");
            begin();
        }
    });
    m_session->initiate();
}

void Agent::answer(const QString &pin)
{
    if (!m_session)
        return;
    m_trouble.clear();
    m_session->setResponse(pin);
}

void Agent::cancelAuthentication()
{
    if (auto *now = m_session.data()) {
        m_session = nullptr;
        now->cancel();
    }
    end();
}

void Agent::end()
{
    if (!m_result)
        return;
    m_result->setCompleted();
    m_result = nullptr;
    Q_EMIT ended();
    if (const QString why = std::exchange(m_refused, {}); !why.isEmpty())
        Q_EMIT refused(why);
}
