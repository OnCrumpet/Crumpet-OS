// The way in from the network: who may knock, and how the TV is found. While it is closed nothing
// listens at all.
#pragma once
#include "decide.h" // of remote/, which knows what a home network is
#include <QDeadlineTimer>
#include <QObject>
#include <QTcpServer>
#include <QTimer>
#include <QUdpSocket>

class Dlna;
class Fcast;
class Stage;

class Door : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString address READ address NOTIFY changed)
    Q_PROPERTY(QString name READ name CONSTANT)
public:
    Door(Stage *stage, const QString &tv, const QString &id, QObject *parent = nullptr);
    ~Door() override;
    void setOpen(bool open);
    bool isOpen() const { return m_open; }
    /// Listens on this address alone, to try a change.
    void useOnly(const QHostAddress &address);
    /// The networks it is on now, or none for the moment.
    void setNets(const QList<decide::Net> &nets);
    /// How long a network may be gone and still be the same one. For the tests.
    void setGrace(std::chrono::milliseconds grace) { m_grace = grace; }
    QString address() const;
    QString name() const { return m_tv; }
    quint16 dlnaPort() const { return m_web.serverPort(); }
    quint16 fcastPort() const { return m_plain.serverPort(); }
Q_SIGNALS:
    void changed();

private:
    void look();
    void settle();
    void shut();
    bool mayIn(const QHostAddress &who) const;
    void knock(QTcpServer *server);
    void readWeb(QTcpSocket *socket);
    void searched();
    void asked();
    /// Tells everyone on the network. `there` is false to say goodbye.
    void shout(bool there);
    QByteArray notice(const QString &kind, const QHostAddress &here, bool there, bool answer) const;
    QHostAddress oursFor(const QHostAddress &who) const;

    Stage *m_stage;
    Dlna *m_dlna;
    Fcast *m_fcast;
    const QString m_tv, m_id;
    QList<QTcpSocket *> m_in; ///< before the servers, whose sockets leave it when they end
    QTcpServer m_web, m_plain;
    QUdpSocket m_ssdp, m_mdns;
    QList<decide::Net> m_nets;
    /// Also those that went a moment ago, and until when they may come back as the same.
    struct Known { decide::Net net; bool here; QDeadlineTimer until; bool over = false; };
    QList<Known> m_known;
    std::chrono::milliseconds m_grace{30000};
    QHostAddress m_only;
    QTimer m_look, m_repeat;
    int m_answers = 0;
    bool m_open = false;
};
