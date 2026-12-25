// Gives phones their page and talks to them. It listens only while a phone may connect: when the
// code is on the screen, or when there is a phone that was paired before.
#pragma once
#include "decide.h"
#include <QHash>
#include <QObject>
#include <QTcpServer>
#include <QTimer>
#include <QWebSocketServer>

class Hands;
class Phones;
class Visit;

class Server : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString address READ address NOTIFY changed)       ///< as someone types it
    Q_PROPERTY(QString code READ shownCode NOTIFY changed)        ///< as someone types it
    Q_PROPERTY(QString link READ link NOTIFY changed)             ///< both, for the picture to scan
    Q_PROPERTY(QStringList here READ here NOTIFY changed)         ///< the phones that are connected
    Q_PROPERTY(bool blocked READ isBlocked NOTIFY changed)        ///< another program has the port
    Q_PROPERTY(bool offline READ isOffline NOTIFY changed)        ///< it looked, and there is no network
    Q_PROPERTY(bool showing READ isShowing WRITE setShowing NOTIFY changed)
public:
    Server(const QString &page, const QString &words, Phones *phones, Hands *hands, QObject *parent = nullptr);
    ~Server() override;
    /// Easy to type. Phones keep it, so it is the only one.
    static constexpr quint16 usualPort = 2468;
    /// To try a change: this address only, also when it is not a network's. With port 0 any will do.
    void useOnly(const QHostAddress &address, quint16 port = usualPort);
    /// The program that shows a picture or a video, or nothing.
    void useViewer(const QString &program) { m_viewer = program; }
    /// Whether there is a browser to open web addresses with.
    void useBrowser(bool there) { m_opens = there; }
    QString address() const;
    QString shownCode() const { return decide::showCode(m_code); }
    QString link() const;
    QStringList here() const;
    /// Connected, and did not ask for anything yet.
    int knocking() const { return m_waiting.size(); }
    bool isBlocked() const { return m_blocked; }
    /// Before the page is in front nobody has looked yet, which is not the same.
    bool isOffline() const { return m_showing && decide::best(m_nets).isNull(); }
    bool isShowing() const { return m_showing; }
    /// Someone is looking at the code, or is not any more: then it stops working.
    void setShowing(bool showing);
Q_SIGNALS:
    void changed();
    void paired(const QString &name);
    void brought(const QString &name, int files, const QString &place);
    void show(const QString &place);
    void open(const QString &link);
    /// Another program has our port, and paired phones would open what that gives them.
    void taken();

private:
    void settle();
    void look();
    void renew();
    void arrived();
    void ask(QTcpSocket *socket);
    void answer(QTcpSocket *socket, const QByteArray &state, const QByteArray &kind = {}, const QByteArray &body = {});
    void visited();
    int strangers(const QHostAddress &from = {}) const;
    struct File {
        QByteArray kind, body;
    };
    QHash<QByteArray, File> m_files;
    Phones *m_phones;
    Hands *m_hands;
    QTcpServer m_door;
    QWebSocketServer m_talk;
    QList<decide::Net> m_nets;
    QHostAddress m_only;
    QList<Visit *> m_visits;
    QList<QTcpSocket *> m_waiting;
    QTimer m_look, m_renew;
    QString m_code, m_viewer;
    bool m_opens = false;
    quint16 m_port = usualPort;
    bool m_showing = false, m_warned = false, m_blocked = false;
};
