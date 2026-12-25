// Whether a child has the TV. The service of the children's profiles knows (docs/FAMILY.md).
#pragma once
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <functional>

class Kids : public QObject
{
    Q_OBJECT
public:
    /// `unit` is there on a system that knows children, also while its service is not.
    explicit Kids(const QString &socket, const QString &unit = {}, QObject *parent = nullptr);
    /// Also true when nobody said yet who is there, and when the service does not answer. Not while a
    /// grown-up lets a phone show something to a child: then lent() says which time that is.
    void ask(const std::function<void(bool child)> &then);
    /// Goes on asking by itself for as long as something is shown.
    void watch(bool on);
    /// Empty, or another text each time that a grown-up lets a phone show something while a child has
    /// the TV. As the service last said.
    QString lent() const { return m_lent; }
    /// The address that was let in this time. The service remembers it, also when casting was closed
    /// meanwhile. Empty if there is none any more: then nobody may this time, see taken().
    QString phone() const { return m_phone; }
    bool taken() const { return m_taken; }
    /// Only the child's own phone may be let in this time, which a grown-up allowed for good. The service
    /// knows which that is, so take() is the question, and nobody at the TV is asked.
    bool only() const { return m_only; }
    /// The first one that is let in now stays the child's own, on other days too.
    bool keeps() const { return m_keeps; }
    /// Lets in this one, or, if it is empty, nobody any more. `then` hears whether that was kept.
    void take(const QString &phone, const std::function<void(bool kept)> &then);
    /// The service last said that a grown-up has the TV. False until it said anything.
    bool grown() const { return m_grown; }
Q_SIGNALS:
    void came();
    /// Such a time began or ended. Said before ask() answers.
    void lentChanged();
    void grownChanged();

private:
    bool known() const;
    void send(const QJsonObject &what, const std::function<void(const QJsonObject &now)> &then);
    void setGrown(bool grown);
    const QString m_socket, m_unit;
    QString m_lent, m_phone;
    bool m_taken = false, m_only = false, m_keeps = false, m_grown = false;
    quint64 m_asked = 0, m_heard = 0; ///< counts what was asked, and the last that had an answer
    QTimer m_again;
};
