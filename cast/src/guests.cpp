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
    m_fades.setObjectName("fades"); // for the test
    m_fades.setParent(this);
    m_fades.setSingleShot(true);
    m_fades.setInterval(10s);
    connect(&m_fades, &QTimer::timeout, this, [this] { settle({}); });
    connect(kids, &Kids::came, this, [this] {
        settle(tr("A child is using this TV now."));
        forget();
    });
    // Whom a grown-up let in for themselves is not let in for a child, nor the other way round.
    connect(kids, &Kids::lentChanged, this, [this] { m_moved && taken() ? moved() : forget(); });
    connect(kids, &Kids::grownChanged, this, &Guests::changed);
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

bool Guests::lent() const { return !m_kids->lent().isEmpty(); }
bool Guests::taken() const { return m_kids->taken(); }
bool Guests::only() const { return m_kids->only(); }
bool Guests::keeps() const { return m_kids->keeps(); }
bool Guests::grown() const { return m_kids->grown(); }

int Guests::allowed() const
{
    return std::count_if(m_in.begin(), m_in.end(), [](const QDeadlineTimer &until) { return !until.hasExpired(); });
}

void Guests::ask(const Guest &guest, const Answer &answer)
{
    // Asked each time, since the child may have come a moment ago.
    m_kids->ask([this, guest, answer, before = m_withdrawals](bool child) {
        if (child)
            return answer(tr("A child is using this TV now."));
        // It was taken back while the answer about the child was on its way.
        if (m_withdrawals != before && m_withdrawn == guest.address)
            return answer(tr("Something else was chosen."));
        if (isIn(guest.address))
            return answer({});
        // The service knows it by more than its address, which may be another one today.
        if (m_kids->only()) {
            m_kids->take(guest.address.toString(), [this, guest, answer, before](bool kept) {
                if (kept) {
                    m_in.clear(); // Its address of before is somebody else's by now.
                    letIn(guest.address);
                }
                answer(!kept ? tr("A child is using this TV now.") : m_withdrawals != before && m_withdrawn == guest.address ? tr("Something else was chosen.") : QString());
            });
            return;
        }
        // The grown-up has gone by now, and the child would be the one to say yes.
        if (taken()) {
            if (m_moved)
                moved();
            if (m_moved || m_kids->phone() != guest.address.toString())
                return answer(tr("A child is using this TV now."));
            letIn(guest.address);
            return answer({});
        }
        const auto no = m_out.constFind(guest.address);
        if (no != m_out.cend() && !no->hasExpired())
            return answer(tr("Someone at the TV said no."));
        if (!m_asking.address.isNull()) {
            if (m_asking.address != guest.address)
                return answer(tr("The TV is asking about someone else. Try again in a minute."));
            // It chose something else before the answer came.
            const Answer earlier = std::exchange(m_answer, answer);
            m_fades.stop();
            return !earlier ? void() : earlier(tr("Something else was chosen."));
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
    m_fades.stop();
    m_asking = {};
    m_stays = false;
    const Answer answer = std::exchange(m_answer, {});
    Q_EMIT changed();
    if (answer)
        answer(why);
}

void Guests::answer(bool yes)
{
    if (m_asking.address.isNull())
        return;
    // Nobody can fill the memory with addresses: each took a person's answer.
    if (!yes) {
        m_out.insert(m_asking.address, QDeadlineTimer(m_no));
        return settle(tr("Someone at the TV said no."));
    }
    // The question may have been up since before a child got the TV. Then Kids::came ends it.
    m_kids->ask([this, who = m_asking.address](bool child) {
        if (child || m_asking.address != who)
            return;
        if (!lent())
            return letIn(who);
        m_kids->take(who.toString(), [this, who](bool kept) {
            if (m_asking.address != who)
                return;
            kept ? letIn(who) : settle(tr("A child is using this TV now."));
        });
    });
}

void Guests::stay(bool on)
{
    if (m_asking.address.isNull())
        return;
    m_stays = on;
    if (on) {
        m_fades.stop();
        m_waits.start();
    } else if (!m_answer) {
        // It gave up in the meantime, and others can only ask when this is gone.
        m_fades.start();
    }
}

void Guests::letIn(const QHostAddress &address)
{
    m_in.insert(address, QDeadlineTimer(m_yes));
    m_moved = false;
    if (m_asking.address == address)
        settle({});
    Q_EMIT changed();
}

void Guests::withdraw(const QHostAddress &address)
{
    m_withdrawn = address;
    ++m_withdrawals;
    if (m_asking.address != address)
        return;
    if (!m_stays)
        m_fades.start();
    if (const Answer earlier = std::exchange(m_answer, {}))
        earlier(tr("Something else was chosen."));
}

void Guests::setTimes(std::chrono::milliseconds yes, std::chrono::milliseconds no, std::chrono::milliseconds question)
{
    m_yes = yes;
    m_no = no;
    m_waits.setInterval(question);
}

void Guests::moved()
{
    // Until the service has heard of it. It may not answer just now, and then lent() is not known either.
    m_moved = true;
    m_kids->take({}, [this](bool kept) { m_moved = m_moved && !kept; });
    forget();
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
