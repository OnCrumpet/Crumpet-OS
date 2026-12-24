// FCast, an open way to cast (https://docs.fcast.org), in its versions 1 to 3. Grayjay speaks it, and
// FCast's own program for Windows, Mac and Linux, which can also send the live screen.
#pragma once
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QTcpSocket>
#include <QTimer>

class Stage;

class Fcast : public QObject
{
    Q_OBJECT
public:
    static constexpr quint16 usualPort = 46899;
    Fcast(Stage *stage, const QString &tv, QObject *parent = nullptr);
    /// Talks to one that was let in at the door.
    void take(QTcpSocket *socket);
    void sendAway();

private:
    enum Op : quint8 { Play = 1, Pause, Resume, Stop, Seek, PlaybackUpdate, VolumeUpdate, SetVolume, PlaybackError, SetSpeed,
                       Version, Ping, Pong, Initial, PlayUpdate, SetPlaylistItem, SubscribeEvent, UnsubscribeEvent, Event };
    struct Sender { QByteArray in; int version = 2; QString name; };
    void read(QTcpSocket *socket);
    void hear(QTcpSocket *socket, quint8 op, const QByteArray &body);
    void say(QTcpSocket *socket, Op op, const QJsonObject &what = {});
    void tell();
    void tellAll(Op op, const QJsonObject &what, int since = 1);
    /// What is shown. Only for those that were let in, since an address can be a secret.
    QJsonObject now() const;

    Stage *m_stage;
    const QString m_tv;
    QHash<QTcpSocket *, Sender> m_senders;
    QTimer m_often;
};
