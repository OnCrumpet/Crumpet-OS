#include "guest.h"
#include "../../remote/src/decide.h"
#include "keeper.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSysInfo>

using namespace Qt::StringLiterals;

// More than the page ever sends ahead. Beyond it, someone only wants to fill the memory.
static constexpr qint64 mostWaiting = 64LL * 1024 * 1024;
// The list of up to 500 files, with long names in long folders, is the largest message.
static constexpr int mostInMessage = 2 * 1024 * 1024, mostInList = 500;

Guest::Guest(QWebSocket *socket, const QString &code, const QByteArray &key, QObject *parent)
    : QObject(parent)
    , m_socket(socket)
    , m_code(code)
    , m_key(key)
{
    socket->setParent(this);
    // One that did not come in yet needs only a line of text.
    socket->setMaxAllowedIncomingFrameSize(4096);
    socket->setMaxAllowedIncomingMessageSize(4096);
    connect(socket, &QWebSocket::textMessageReceived, this, &Guest::hello);
    connect(socket, &QWebSocket::binaryMessageReceived, this, &Guest::sealed);
    connect(socket, &QWebSocket::disconnected, this, [this] {
        m_ended = true;
        Q_EMIT stop();
        Q_EMIT ended();
    });
    m_patience.setSingleShot(true);
    connect(&m_patience, &QTimer::timeout, this, [this] { end(u"slow"_s); });
    m_patience.start(patience);

    // A computer that is closed just falls silent.
    connect(socket, &QWebSocket::pong, this, [this] { m_alive = true; });
    connect(&m_pulse, &QTimer::timeout, this, [this] {
        if (!m_alive)
            return end(u"silent"_s);
        m_alive = false;
        m_socket->ping();
    });
    m_pulse.start(pulse);
}

void Guest::end(const QString &why)
{
    if (m_ended)
        return;
    m_ended = true;
    Q_EMIT stop();
    m_socket->close(QWebSocketProtocol::CloseCodePolicyViolated, why);
    // One that does not answer would otherwise stay.
    QTimer::singleShot(2000, m_socket, [this] { m_socket->abort(); });
}

void Guest::codeGone()
{
    if (!m_in && m_asked == "code"_L1)
        end(u"code"_s);
    m_code.clear();
}

void Guest::keyGone()
{
    if (!m_in && m_asked == "again"_L1)
        end(u"unknown"_s);
    if (!m_in)
        m_key.clear();
}

void Guest::hello(const QString &text)
{
    if (m_ended)
        return;
    const QJsonObject said = QJsonDocument::fromJson(text.toUtf8()).object();
    m_asked = said[u"who"].toString();
    const bool byCode = m_asked == "code"_L1;
    if (m_seal || (!byCode && m_asked != "again"_L1))
        return end(u"odd"_s);
    if (byCode ? m_code.isEmpty() : m_key.isEmpty())
        return end(byCode ? u"code"_s : u"unknown"_s);
    m_seal = std::make_unique<Seal>(byCode ? Seal::secretOf(m_code) : m_key, QByteArray::fromBase64(said[u"key"].toString().toLatin1()));
    if (!m_seal->isValid())
        return end(u"odd"_s);
    // It has to prove itself first. Something sealed for it before that would let anyone who asks
    // try all codes on it at home.
    m_socket->sendTextMessage(QString::fromLatin1(QJsonDocument(QJsonObject{{u"key"_s, QString::fromLatin1(m_seal->ours().toBase64())}}).toJson(QJsonDocument::Compact)));
}

void Guest::sealed(const QByteArray &bytes)
{
    if (m_ended)
        return;
    m_alive = true; // On a slow network, what it answers to the ping waits behind megabytes of a film.
    const auto plain = m_seal ? m_seal->open(bytes) : std::nullopt;
    if (!plain && !m_in && m_asked == "code"_L1) {
        // Slowly, for one that tries codes. Until then it takes up one of its few places.
        disconnect(m_socket, &QWebSocket::binaryMessageReceived, this, nullptr);
        QTimer::singleShot(1000, this, [this] { end(u"code"_s); });
        return;
    }
    if (!plain)
        return end(m_in ? u"odd"_s : u"unknown"_s);
    if (m_in)
        return take(*plain);
    m_name = QJsonDocument::fromJson(*plain).object()[u"name"].toString();
    // Only one of these, so that nothing a device calls itself gets onto the screen.
    static const QStringList kinds = {u"Windows computer"_s, u"Mac"_s, u"Linux computer"_s, u"Chromebook"_s, u"Android phone"_s, u"iPhone"_s, u"iPad"_s};
    if (!kinds.contains(m_name))
        m_name = u"Old device"_s;
    if (m_asked == "code"_L1)
        m_key = Seal::random(Seal::keySize);
    m_in = true;
    m_patience.stop();
    m_socket->setMaxAllowedIncomingFrameSize(mostInMessage);
    m_socket->setMaxAllowedIncomingMessageSize(mostInMessage);
    Q_EMIT cameIn();
}

void Guest::serve(Keeper *keeper)
{
    m_keeper = keeper;
    connect(this, &Guest::check, keeper, &Keeper::check);
    connect(this, &Guest::begin, keeper, &Keeper::begin);
    connect(this, &Guest::part, keeper, &Keeper::take);
    connect(this, &Guest::stop, keeper, &Keeper::stop);
    connect(keeper, &Keeper::checked, this, [this](const QJsonArray &want, const QJsonArray &have, qint64 room) {
        say({{u"t"_s, u"want"_s}, {u"want"_s, want}, {u"have"_s, have}, {u"room"_s, room}});
    });
    connect(keeper, &Keeper::got, this, [this](qint64 bytes) { say({{u"t"_s, u"got"_s}, {u"size"_s, bytes}}); });
    connect(keeper, &Keeper::kept, this, [this](const QJsonArray &ids, int same) { say({{u"t"_s, u"kept"_s}, {u"ids"_s, ids}, {u"same"_s, same}}); });
    connect(keeper, &Keeper::refused, this, [this](int id, const QString &why) { say({{u"t"_s, u"refused"_s}, {u"i"_s, id}, {u"why"_s, why}}); });
    say({{u"t"_s, u"in"_s}, {u"here"_s, QSysInfo::machineHostName()}, {u"part"_s, partSize}, {u"key"_s, QString::fromLatin1(m_key.toBase64())},
         {u"contacts"_s, Keeper::hasContacts()}});
}

void Guest::say(const QJsonObject &what)
{
    if (!m_ended)
        m_socket->sendBinaryMessage(m_seal->close(QJsonDocument(what).toJson(QJsonDocument::Compact)));
}

void Guest::take(const QByteArray &plain)
{
    if (!m_keeper)
        return;
    // The keeper takes off again what it has looked at.
    const auto weighs = [this](qint64 weight) {
        if (m_keeper->waiting.fetch_add(weight) <= mostWaiting)
            return true;
        m_keeper->waiting -= weight;
        end(u"odd"_s);
        return false;
    };
    if (plain.startsWith('\x01')) {
        if (weighs(plain.size() - 1))
            Q_EMIT part(plain.sliced(1));
        return;
    }
    const QJsonObject said = QJsonDocument::fromJson(plain).object();
    const QString what = said[u"t"].toString();
    if (what == "list"_L1) {
        const QJsonArray files = said[u"files"].toArray();
        if (files.size() > mostInList)
            return end(u"odd"_s);
        if (weighs(plain.size()))
            Q_EMIT check(files, plain.size());
    } else if (what == "file"_L1) {
        if (weighs(plain.size()))
            Q_EMIT begin(said[u"i"].toInt(), said[u"shelf"].toString(), said[u"path"].toString(), said[u"size"].toInteger(-1), said[u"when"].toInteger(), plain.size());
    } else if (what == "stop"_L1) {
        Q_EMIT stop();
    } else if (what == "sum"_L1) {
        Q_EMIT announced(said[u"files"].toInteger(), said[u"bytes"].toInteger());
    } else if (what == "left"_L1) {
        Q_EMIT leftBehind(said[u"count"].toInt(), said[u"first"].toArray());
    } else if (what == "rest"_L1) {
        Q_EMIT rests();
    }
}
