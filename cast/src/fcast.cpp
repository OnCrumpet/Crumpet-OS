#include "fcast.h"
#include "stage.h"
#include <QDateTime>
#include <QJsonDocument>
#include <QPointer>
#include <QtEndian>

using namespace Qt::StringLiterals;

static constexpr quint32 longest = 32000;
static qint64 clockNow() { return QDateTime::currentMSecsSinceEpoch(); }

Fcast::Fcast(Stage *stage, const QString &tv, QObject *parent)
    : QObject(parent)
    , m_stage(stage)
    , m_tv(tv)
{
    m_often.setInterval(1000);
    connect(&m_often, &QTimer::timeout, this, &Fcast::tell);
    connect(stage, &Stage::changed, this, [this] {
        m_stage->busy() ? m_often.start() : m_often.stop();
        // Many things change at once.
        static constexpr int soon = 50;
        if (!property("telling").toBool()) {
            setProperty("telling", true);
            QTimer::singleShot(soon, this, [this] { setProperty("telling", false); tell(); });
        }
    });
    connect(stage, &Stage::turned, this, [this] { tellAll(PlayUpdate, {{u"generationTime"_s, clockNow()}, {u"playData"_s, now()}}, 3); });
    connect(stage, &Stage::failed, this, [this](const QString &why) { tellAll(PlaybackError, {{u"message"_s, why}}); });
}

QJsonObject Fcast::now() const
{
    if (m_stage->items().isEmpty())
        return {};
    const Item &item = m_stage->items()[m_stage->at()];
    return {{u"container"_s, item.mime}, {u"url"_s, item.url.toString(QUrl::FullyEncoded)}, {u"metadata"_s, QJsonObject{{u"type"_s, 0}, {u"title"_s, item.title}}}};
}

void Fcast::take(QTcpSocket *socket)
{
    socket->setParent(this);
    socket->setReadBufferSize(64 * 1024);
    socket->setSocketOption(QAbstractSocket::KeepAliveOption, 1);
    m_senders.insert(socket, {});
    connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
        m_senders.remove(socket);
        socket->deleteLater();
    });
    connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
    say(socket, Version, {{u"version"_s, 3}});
    read(socket);
}

void Fcast::sendAway()
{
    const auto all = m_senders.keys();
    for (QTcpSocket *socket : all)
        socket->abort();
}

void Fcast::read(QTcpSocket *socket)
{
    const auto sender = m_senders.find(socket);
    if (sender == m_senders.end())
        return;
    sender->in += socket->readAll();
    // Hearing one can end the connection, and with it the sender.
    while (m_senders.contains(socket)) {
        QByteArray &in = m_senders[socket].in;
        if (in.size() < 5)
            return;
        const quint32 size = qFromLittleEndian<quint32>(in.constData());
        // Also what a web page in someone's browser would send here.
        if (size < 1 || size > longest)
            return socket->abort();
        if (in.size() < qsizetype(4 + size))
            return;
        const quint8 op = in[4];
        const QByteArray body = in.sliced(5, size - 1);
        in.remove(0, 4 + size);
        hear(socket, op, body);
    }
}

void Fcast::say(QTcpSocket *socket, Op op, const QJsonObject &what)
{
    const QByteArray body = what.isEmpty() ? QByteArray() : QJsonDocument(what).toJson(QJsonDocument::Compact);
    // One that does not listen must not fill the memory.
    if (body.size() >= longest || socket->bytesToWrite() > 256 * 1024)
        return;
    QByteArray head(5, 0);
    qToLittleEndian(quint32(body.size() + 1), head.data());
    head[4] = op;
    socket->write(head + body);
}

void Fcast::tellAll(Op op, const QJsonObject &what, int since)
{
    const auto all = m_senders.keys();
    for (QTcpSocket *socket : all)
        if (m_senders.value(socket).version >= since && m_stage->guests()->knows(socket->peerAddress()))
            say(socket, op, what);
}

void Fcast::tell()
{
    const Player *player = m_stage->player();
    const Player::State state = player->state();
    QJsonObject update{{u"generationTime"_s, clockNow()}, {u"state"_s, state == Player::Paused ? 2 : state == Player::Idle ? 0 : 1},
                       {u"time"_s, player->at()}, {u"duration"_s, player->length()}, {u"speed"_s, player->speed()}};
    if (m_stage->items().size() > 1)
        update[u"itemIndex"_s] = m_stage->at();
    tellAll(PlaybackUpdate, update);
    tellAll(VolumeUpdate, {{u"generationTime"_s, clockNow()}, {u"volume"_s, player->volume()}}, 1);
}

void Fcast::hear(QTcpSocket *socket, quint8 op, const QByteArray &body)
{
    const QJsonObject said = body.isEmpty() ? QJsonObject() : QJsonDocument::fromJson(body).object();
    const QHostAddress from = socket->peerAddress();
    Sender &sender = m_senders[socket];
    switch (op) {
    case Version:
        sender.version = std::clamp(said[u"version"].toInt(), 1, 3);
        if (sender.version >= 3)
            say(socket, Initial, {{u"displayName"_s, m_tv}, {u"appName"_s, u"Crumpet Cast"_s}, {u"appVersion"_s, u"1"_s}});
        return;
    case Ping:
        return say(socket, Pong);
    case Initial:
        sender.name = rules::plain(said[u"displayName"].toString(), 40);
        return;
    case Play: {
        int at = 0;
        const QList<Item> items = rules::readPlay(said, &at);
        const Guest guest{from, sender.name.isEmpty() ? tr("A phone or computer") : sender.name};
        const QPointer<QTcpSocket> back(socket);
        return m_stage->show(guest, items, at, [this, back](const QString &why) {
            if (back && !why.isEmpty())
                say(back, PlaybackError, {{u"message"_s, why}});
        });
    }
    default:
        break;
    }
    // The rest steers what is shown.
    if (!m_stage->guests()->isIn(from))
        return;
    Player *player = m_stage->player();
    const auto number = [&](QStringView name) { return said[name].isDouble() ? std::optional(said[name].toDouble()) : std::nullopt; };
    switch (op) {
    case Pause: return player->pause(true);
    case Resume: return player->pause(false);
    case Stop: return m_stage->finish();
    case Seek: if (const auto to = number(u"time")) player->seek(*to); return;
    case SetVolume: if (const auto to = number(u"volume")) player->setVolume(*to); return;
    case SetSpeed: if (const auto to = number(u"speed")) player->setSpeed(*to); return;
    case SetPlaylistItem: if (const auto to = number(u"itemIndex"); to && *to >= 0 && *to < 10000) m_stage->jump(int(*to)); return;
    default: return; // Keys and other news that a sender can ask for are not told.
    }
}
