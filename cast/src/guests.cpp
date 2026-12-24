#include "guests.h"
#include "kids.h"
#include "rules.h"

using namespace std::chrono_literals;

Guests::Guests(Kids *kids, QObject *parent)
    : QObject(parent)
    , m_kids(kids)
{
    m_waits.setObjectName("waits"); // for the test
    m_waits.setParent(this);
    m_waits.setSingleShot(true);
    // Long enough to leave a film and find the page.
    setTimes(std::chrono::seconds(rules::yesFor), std::chrono::seconds(rules::noFor), 3min);
    // Nobody was there, or nobody wanted to say. That is no answer for the next time.
    connect(&m_waits, &QTimer::timeout, this, [this] { settle(tr("Nobody at the TV answered. Try again when someone is there.")); });
    connect(kids, &Kids::came, this, [this] {
        settle(tr("A child is using this TV now."));
        forget();
    });
}

bool Guests::isIn(const QHostAddress &address)
{
    const auto until = m_in.find(address);
    if (until == m_in.end())
        return false;
    if (until->hasExpired()) {
        m_in.erase(until);
        Q_EMIT changed();
        return false;
    }
    *until = QDeadlineTimer(m_yes);
    return true;
}

int Guests::allowed() const
{
    return std::count_if(m_in.begin(), m_in.end(), [](const QDeadlineTimer &until) { return !until.hasExpired(); });
}

void Guests::ask(const Guest &guest, const Answer &answer)
{
    // Asked each time, since the child may have come a moment ago.
    m_kids->ask([this, guest, answer](bool child) {
        if (child)
            return answer(tr("A child is using this TV now."));
        if (isIn(guest.address))
            return answer({});
        const auto no = m_out.constFind(guest.address);
        if (no != m_out.cend() && !no->hasExpired())
            return answer(tr("Someone at the TV said no."));
        if (!m_asking.address.isNull()) {
            if (m_asking.address != guest.address)
                return answer(tr("The TV is asking about someone else. Try again in a minute."));
            // It chose something else before the answer came.
            const Answer earlier = std::exchange(m_answer, answer);
            return earlier(tr("Something else was chosen."));
        }
        m_asking = guest;
        m_answer = answer;
        m_waits.start();
        Q_EMIT changed();
        Q_EMIT asks(asking(), askingFrom());
    });
}

void Guests::settle(const QString &why)
{
    if (m_asking.address.isNull())
        return;
    m_waits.stop();
    m_asking = {};
    const Answer answer = std::exchange(m_answer, {});
    Q_EMIT changed();
    answer(why);
}

void Guests::answer(bool yes)
{
    if (m_asking.address.isNull())
        return;
    // Nobody can fill the memory with addresses: each took a person's answer.
    if (yes)
        m_in.insert(m_asking.address, QDeadlineTimer(m_yes));
    else
        m_out.insert(m_asking.address, QDeadlineTimer(m_no));
    settle(yes ? QString() : tr("Someone at the TV said no."));
}

void Guests::withdraw(const QHostAddress &address)
{
    if (m_asking.address == address)
        settle(tr("Something else was chosen."));
}

void Guests::setTimes(std::chrono::milliseconds yes, std::chrono::milliseconds no, std::chrono::milliseconds question)
{
    m_yes = yes;
    m_no = no;
    m_waits.setInterval(question);
}

void Guests::forget()
{
    // Also a question: on another network the address may be somebody else's by now.
    settle(tr("Nobody at the TV answered. Try again when someone is there."));
    m_in.clear();
    m_out.clear();
    Q_EMIT changed();
    Q_EMIT emptied();
}
