// Who may show something on the TV. Nobody may until someone at the TV said so.
#pragma once
#include <QDeadlineTimer>
#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QTimer>
#include <functional>

class Kids;

struct Guest {
    QHostAddress address;
    QString name; ///< what it calls itself. That may be a lie, so the address is always shown too
};

class Guests : public QObject
{
    Q_OBJECT
    /// The one who is waiting for an answer, or empty.
    Q_PROPERTY(QString asking READ asking NOTIFY changed)
    Q_PROPERTY(QString askingFrom READ askingFrom NOTIFY changed)
    /// How many may show something without being asked about.
    Q_PROPERTY(int allowed READ allowed NOTIFY changed)
    /// A child has the TV, and a grown-up lets one phone show something: no second one is let in.
    Q_PROPERTY(bool lent READ lent NOTIFY changed)
    /// That one was let in already.
    Q_PROPERTY(bool taken READ taken NOTIFY changed)
    /// Only the child's own phone is let in, and nobody is asked.
    Q_PROPERTY(bool only READ only NOTIFY changed)
    /// The one that is let in now is let in from then on.
    Q_PROPERTY(bool keeps READ keeps NOTIFY changed)
    /// It is known that a grown-up has the TV, so its settings may be changed.
    Q_PROPERTY(bool grown READ grown NOTIFY changed)
public:
    explicit Guests(Kids *kids, QObject *parent = nullptr);
    /// Empty if it may, or else why not, for the person who sends it.
    using Answer = std::function<void(const QString &why)>;
    void ask(const Guest &guest, const Answer &answer);
    /// Whether it was let in, and so may also pause, turn up and stop. Using it keeps it in.
    bool isIn(const QHostAddress &address);
    /// The same, without keeping it in.
    bool knows(const QHostAddress &address) const { return !m_in.value(address, QDeadlineTimer(0)).hasExpired(); }

    /// What it shows goes on, so it is not away.
    void keep(const QHostAddress &address) { if (knows(address)) isIn(address); }
    /// The one who asked wants something else now. The question stays for a moment, since most ask
    /// again at once, and one that comes and goes could not be answered. A yes then only lets it in.
    void withdraw(const QHostAddress &address);
    /// How long a yes, a no and the question last. For the tests.
    void setTimes(std::chrono::milliseconds yes, std::chrono::milliseconds no, std::chrono::milliseconds question);

    QString asking() const { return m_asking.name; }
    QString askingFrom() const { return m_asking.address.isNull() ? QString() : m_asking.address.toString(); }
    int allowed() const;
    bool lent() const;
    bool taken() const;
    bool only() const;
    bool keeps() const;
    bool grown() const;

    Q_INVOKABLE void answer(bool yes);
    /// Someone at the TV is about to answer, so it does not go away under their hands,
    /// also if the one who asked gives up now.
    Q_INVOKABLE void stay(bool on);
    /// Everyone has to ask again.
    Q_INVOKABLE void forget();
    /// The TV is on another network, where an address is somebody else's.
    void moved();
Q_SIGNALS:
    void changed();
    /// Someone new asks, and has to be shown.
    void asks(const QString &name, const QString &from);
    /// Nobody is let in any more.
    void emptied();

private:
    void settle(const QString &why);
    void letIn(const QHostAddress &address);
    Kids *m_kids;
    std::chrono::milliseconds m_yes, m_no;
    QHash<QHostAddress, QDeadlineTimer> m_in, m_out;
    Guest m_asking;
    Answer m_answer;
    QTimer m_waits, m_fades;
    bool m_stays = false;
    QHostAddress m_withdrawn;
    int m_withdrawals = 0;
    bool m_moved = false; // and the service does not know yet
};
