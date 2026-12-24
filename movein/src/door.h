// Gives the old device its page and lets it in. It listens only while this app is open, and takes one
// device at a time. What the screen shows is asked here as well.
#pragma once
#include "../../remote/src/decide.h"
#include <QDBusUnixFileDescriptor>
#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QTcpServer>
#include <QThread>
#include <QTimer>
#include <QVariantList>
#include <QWebSocketServer>

class Guest;
class Keeper;

class Door : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString address READ address NOTIFY changed)   ///< as someone types it
    Q_PROPERTY(QString code READ shownCode NOTIFY changed)    ///< as someone types it
    Q_PROPERTY(QString link READ link NOTIFY changed)         ///< both, for the picture to scan
    Q_PROPERTY(QString guest READ guest NOTIFY changed)       ///< "Windows computer", also when it is gone for now
    Q_PROPERTY(bool here READ isHere NOTIFY changed)          ///< it is connected
    Q_PROPERTY(bool resting READ isResting NOTIFY changed)    ///< it has nothing more to bring for now
    Q_PROPERTY(qint64 files MEMBER m_files NOTIFY moved)
    Q_PROPERTY(qint64 filesHere READ filesHere NOTIFY moved)
    Q_PROPERTY(double share READ share NOTIFY moved)          ///< 0 to 1
    Q_PROPERTY(int minutes READ minutes NOTIFY moved)         ///< that it still takes, or -1
    Q_PROPERTY(qint64 same MEMBER m_same NOTIFY moved)
    Q_PROPERTY(QVariantMap what READ what NOTIFY moved)       ///< how many came: { pictures: 3 }
    Q_PROPERTY(QVariantList left MEMBER m_left NOTIFY moved)  ///< { name, why }, the first hundred
    Q_PROPERTY(int leftCount MEMBER m_leftCount NOTIFY moved)
public:
    Door(const QString &page, const QString &words, QObject *parent = nullptr);
    ~Door() override;
    /// For tests: this address only, and also when it is not a network's.
    void useOnly(const QHostAddress &address);
    QString address() const;
    QString shownCode() const { return decide::showCode(m_code); }
    QString link() const;
    QString guest() const { return m_guestName; }
    bool isHere() const { return m_guest; }
    bool isResting() const { return m_resting; }
    qint64 filesHere() const { return m_done; }
    double share() const { return m_bytes > 0 ? std::min(1.0, double(m_came) / double(m_bytes)) : m_files > 0 ? std::min(1.0, double(m_done) / double(m_files)) : 0; }
    int minutes() const;
    QVariantMap what() const { return m_what.toVariantMap(); }
    /// Someone is looking at the code, or is not any more: then it stops working.
    void setShowing(bool showing);
    /// Lets this one go, for the next.
    Q_INVOKABLE void another();
    /// A program on this device, by whichever of its addresses.
    static bool isOwn(const QHostAddress &peer, const QHostAddress &local, const QList<decide::Net> &nets);
    /// How long a code works, in milliseconds. A test can't wait so long.
    static inline int codeLasts = 10 * 60 * 1000;
Q_SIGNALS:
    void changed();
    void moved();

private:
    void look();
    void renew();
    void arrived();
    void ask(QTcpSocket *socket);
    void answer(QTcpSocket *socket, const QByteArray &state, const QByteArray &kind = {}, const QByteArray &body = {});
    void visited();
    void letIn(Guest *guest);
    void serve();
    void forget();
    void stayAwake(bool awake);
    int strangers(const QHostAddress &from = {}) const;
    struct File {
        QByteArray kind, body;
    };
    QHash<QByteArray, File> m_pages;
    QTcpServer m_door;
    QWebSocketServer m_talk;
    QList<decide::Net> m_nets;
    QHostAddress m_only;
    QList<Guest *> m_guests;
    QList<QTcpSocket *> m_waiting;
    QTimer m_look, m_renew, m_tick;
    QString m_code, m_guestName;
    QByteArray m_key;
    Guest *m_guest = nullptr;
    Keeper *m_keeper;
    QThread m_thread;
    QDBusUnixFileDescriptor m_awake;
    bool m_showing = false, m_resting = false;
    bool m_isNew = false; ///< This one brought nothing yet: the counts start over.
    int m_visit = 0;
    qint64 m_files = 0, m_bytes = 0, m_done = 0, m_came = 0, m_same = 0;
    QJsonObject m_what;
    QVariantList m_left;
    int m_leftCount = 0;
    /// How much had come, second by second, of the last half minute.
    QList<qint64> m_pace;
};
