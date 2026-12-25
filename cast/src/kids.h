// Whether a child has the TV. The service of the children's profiles knows (docs/FAMILY.md).
#pragma once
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
Q_SIGNALS:
    void came();
    /// Such a time began or ended. Said before ask() answers.
    void lentChanged();

private:
    bool known() const;
    const QString m_socket, m_unit;
    QString m_lent;
    QTimer m_again;
};
