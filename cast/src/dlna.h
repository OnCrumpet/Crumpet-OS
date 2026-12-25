// The TV as a "digital media renderer" (UPnP AV), which Windows, many Android apps and network
// drives know as DLNA. It is written from the public specifications at openconnectivity.org.
#pragma once
#include "rules.h"
#include <QDeadlineTimer>
#include <QHash>
#include <QObject>
#include <QTcpSocket>
#include <QTimer>

class Stage;

class Dlna : public QObject
{
    Q_OBJECT
public:
    /// `id` is this TV's own, and stays the same.
    Dlna(Stage *stage, const QString &tv, const QString &id, QObject *parent = nullptr);
    struct Asked { QByteArray method, path; QHash<QByteArray, QByteArray> headers; QByteArray body; };
    /// The answer to one request, headers and all.
    QByteArray answer(const Asked &asked, const QHostAddress &from);
    /// What can be looked for: this device and its three services.
    static QStringList kinds(const QString &id);
    void sendAway();

private:
    using Values = QList<std::pair<QString, QString>>;
    /// What happens when an action is asked for. A number is UPnP's for what went wrong.
    int act(const QString &service, const QString &name, const QHash<QString, QString> &with, const QHostAddress &from, Values *out);
    int play(const QHostAddress &from);
    /// The question about what was chosen before is no longer worth an answer.
    void takeBack(const QHostAddress &from);
    /// Whether this one may know what is shown. Others only learn whether it is free.
    bool mayKnow(const QHostAddress &from) const;
    /// What is news to those who subscribed.
    QByteArray news(const QString &service, bool mine) const;
    QByteArray subscribe(const QString &service, const Asked &asked, const QHostAddress &from);
    void tell();
    void deliver(const QString &sid);
    QString state() const;

    struct Listener { QString service; QHostAddress address; quint16 port; QByteArray path; QDeadlineTimer until; quint32 count = 0; QByteArray last = {}; bool busy = false; };
    Stage *m_stage;
    const QString m_tv, m_id;
    Item m_chosen, m_next;
    QString m_about, m_nextAbout;
    QHostAddress m_from;    ///< who chose it
    int m_try = 0;          ///< whose answer still counts
    bool m_asks = false, m_ours = false, m_bad = false;
    QHash<QString, Listener> m_listeners;
    QTimer m_soon;
};
