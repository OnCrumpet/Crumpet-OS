#include "door.h"
#include "guest.h"
#include "keeper.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QNetworkInterface>
#include <QTcpSocket>
#include <QWebSocket>

using namespace Qt::StringLiterals;

// Easy to type, and next to that of the remote. If another program has it, any other will do: the
// screen says which, and no device keeps it for later.
static constexpr quint16 usualPort = 2469;
// So that nobody can fill the memory. A browser alone opens six at once.
static constexpr int mostStrangers = 48, mostStrangersEach = 12, mostGuests = 16;

Door::Door(const QString &page, const QString &words, QObject *parent)
    : QObject(parent)
    , m_talk(u"crumpet-movein"_s, QWebSocketServer::NonSecureMode)
    , m_keeper(new Keeper)
{
    for (const auto &[path, name, kind] : {std::tuple{"/", "index.html", "text/html; charset=utf-8"}, {"/movein.js", "movein.js", "text/javascript; charset=utf-8"},
                                           {"/sort.js", "sort.js", "text/javascript; charset=utf-8"}, {"/nacl.js", "nacl.js", "text/javascript; charset=utf-8"},
                                           {"/movein.css", "movein.css", "text/css; charset=utf-8"}, {"/icon.svg", "icon.svg", "image/svg+xml"}}) {
        QFile file(page + u'/' + QLatin1StringView(name));
        if (file.open(QFile::ReadOnly))
            m_pages.insert(path, {kind, file.readAll()});
        else
            qWarning("%s is missing", qPrintable(file.fileName()));
    }
    // The page asks for the one that the old device is set to.
    for (const QString &name : QDir(words).entryList({u"*.json"_s}))
        if (QFile file(words + u'/' + name); file.open(QFile::ReadOnly))
            m_pages.insert("/words/" + name.toLatin1(), {"application/json; charset=utf-8", file.readAll()});
    connect(&m_door, &QTcpServer::newConnection, this, &Door::arrived);
    connect(&m_talk, &QWebSocketServer::newConnection, this, &Door::visited);
    // Cables are pulled and routers give out new addresses.
    m_look.setInterval(5000);
    connect(&m_look, &QTimer::timeout, this, &Door::look);
    m_renew.setInterval(codeLasts);
    connect(&m_renew, &QTimer::timeout, this, &Door::renew);
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, [this] {
        m_pace << m_came;
        if (m_pace.size() > 31)
            m_pace.removeFirst();
        Q_EMIT moved();
    });

    m_keeper->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_keeper, &QObject::deleteLater);
    connect(m_keeper, &Keeper::got, this, [this](qint64 bytes) { m_came += bytes; });
    connect(m_keeper, &Keeper::checked, this, [this](const QJsonArray &, const QJsonArray &have) { m_same += have.size(); });
    connect(m_keeper, &Keeper::kept, this, [this](const QJsonArray &ids, int same, const QJsonObject &what) {
        m_done += ids.size();
        m_same += same;
        for (auto it = what.begin(); it != what.end(); ++it)
            m_what[it.key()] = m_what[it.key()].toInt() + it.value().toInt();
    });
    connect(m_keeper, &Keeper::turned, this, [this](int visit) {
        if (visit == m_visit && m_guest)
            serve();
    });
    m_thread.start();

    look();
    m_look.start();
}

Door::~Door()
{
    // Before the door: what they talk through belongs to it.
    for (Guest *guest : QList(m_guests)) {
        disconnect(guest, nullptr, this, nullptr);
        delete guest;
    }
    // Those that only knocked end with the door, when the list of them is gone already.
    for (QTcpSocket *socket : std::as_const(m_waiting))
        disconnect(socket, nullptr, this, nullptr);
    m_thread.quit();
    m_thread.wait();
}

void Door::useOnly(const QHostAddress &address)
{
    m_only = address;
    m_door.close();
    look();
}

void Door::look()
{
    QList<decide::Net> nets;
    if (!m_only.isNull()) {
        nets << decide::Net{m_only, 32};
    } else {
        for (const QNetworkInterface &face : QNetworkInterface::allInterfaces()) {
            // Not what programs make up: virtual machines and tunnels to somewhere else.
            if (!face.flags().testFlags(QNetworkInterface::IsUp | QNetworkInterface::IsRunning)
                || (face.type() != QNetworkInterface::Ethernet && face.type() != QNetworkInterface::Wifi)
                || !QFile::exists(u"/sys/class/net/%1/device"_s.arg(face.name())))
                continue;
            for (const QNetworkAddressEntry &entry : face.addressEntries())
                if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !entry.ip().isLinkLocal())
                    nets << decide::Net{entry.ip(), entry.prefixLength()};
        }
    }
    if (!m_door.isListening()) {
        const QHostAddress where = m_only.isNull() ? QHostAddress(QHostAddress::AnyIPv4) : m_only;
        if (!m_door.listen(where, usualPort) && !m_door.listen(where))
            qWarning("Nothing can connect: %s", qPrintable(m_door.errorString()));
    }
    const auto same = [](const decide::Net &one, const decide::Net &other) { return one.address == other.address && one.prefix == other.prefix; };
    if (std::equal(nets.begin(), nets.end(), m_nets.begin(), m_nets.end(), same))
        return;
    m_nets = nets;
    Q_EMIT changed();
}

void Door::setShowing(bool showing)
{
    if (m_showing == showing)
        return;
    m_showing = showing;
    renew();
}

void Door::renew()
{
    // One device at a time: while it is here, no other can come in.
    const bool shows = m_showing && !m_guest;
    m_code = shows ? decide::newCode() : QString();
    if (shows)
        m_renew.start();
    else
        m_renew.stop();
    for (Guest *guest : QList(m_guests))
        guest->codeGone();
    Q_EMIT changed();
}

QString Door::address() const
{
    const QHostAddress best = decide::best(m_nets);
    return best.isNull() || !m_door.isListening() ? QString() : best.toString() + u':' + QString::number(m_door.serverPort());
}

QString Door::link() const
{
    // What comes after "#" stays in the old device: a browser never sends it.
    return address().isEmpty() || m_code.isEmpty() ? QString() : u"http://%1/#%2"_s.arg(address(), m_code);
}

int Door::strangers(const QHostAddress &from) const
{
    const auto counts = [&](const QHostAddress &one) { return from.isNull() || one == from; };
    return std::count_if(m_waiting.begin(), m_waiting.end(), [&](const QTcpSocket *socket) { return counts(socket->peerAddress()); })
        + std::count_if(m_guests.begin(), m_guests.end(), [&](const Guest *guest) { return !guest->isIn() && counts(guest->from()); });
}

bool Door::isOwn(const QHostAddress &peer, const QHostAddress &local, const QList<decide::Net> &nets)
{
    const auto is = [&](const QHostAddress &one) { return peer.isEqual(one, QHostAddress::ConvertV4MappedToIPv4); };
    return is(local) || peer.isLoopback() || std::any_of(nets.begin(), nets.end(), [&](const decide::Net &net) { return is(net.address); });
}

void Door::arrived()
{
    while (QTcpSocket *socket = m_door.nextPendingConnection()) {
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        // No program on this device has anything to bring.
        const bool own = m_only.isNull() && isOwn(socket->peerAddress(), socket->localAddress(), m_nets);
        if (own || !decide::isNear(socket->peerAddress(), m_nets) || strangers() >= mostStrangers || strangers(socket->peerAddress()) >= mostStrangersEach) {
            socket->abort();
            continue;
        }
        socket->setReadBufferSize(64 * 1024);
        m_waiting << socket;
        connect(socket, &QObject::destroyed, this, [this, socket] { m_waiting.removeOne(socket); });
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { ask(socket); });
        // For all of it, however slowly it trickles in.
        QTimer::singleShot(10000, socket, [this, socket] {
            if (m_waiting.contains(socket))
                socket->abort();
        });
    }
}

void Door::ask(QTcpSocket *socket)
{
    // Only looked at: if it wants to talk, the part of Qt that does so has to see it again.
    bool bad = false;
    const auto ask = decide::readAsk(socket->peek(16384), &bad);
    if (bad)
        return answer(socket, "400 Bad Request");
    if (!ask)
        return;
    disconnect(socket, &QTcpSocket::readyRead, this, nullptr);
    if (!decide::isOurs(ask->host, m_nets, m_door.serverPort()))
        return answer(socket, "403 Forbidden");
    if (ask->method != "GET")
        return answer(socket, "405 Method Not Allowed");
    if (ask->socket) {
        // Only for our own page, not for one from the internet that is open on the same device.
        if (ask->path != "/talk" || ask->origin != "http://" + ask->host || m_guests.size() >= mostGuests)
            return answer(socket, "403 Forbidden");
        m_waiting.removeOne(socket);
        disconnect(socket, &QTcpSocket::disconnected, socket, nullptr);
        disconnect(socket, &QObject::destroyed, this, nullptr);
        // Qt hands over a message only once all of it is there, so it has to fit.
        socket->setReadBufferSize(4 * 1024 * 1024);
        m_talk.handleConnection(socket);
        Q_EMIT socket->readyRead();
        return;
    }
    const auto page = m_pages.constFind(ask->path);
    if (page == m_pages.constEnd())
        return answer(socket, "404 Not Found");
    // The old device may speak another language, and then sends people to a name that is not on the screen.
    QByteArray body = page->body;
    if (ask->path == "/")
        body.replace("data-app=\"Move in\"", "data-app=\"" + QCoreApplication::translate("", "Move in").toHtmlEscaped().toUtf8() + "\"");
    answer(socket, "200 OK", page->kind, body);
}

void Door::answer(QTcpSocket *socket, const QByteArray &state, const QByteArray &kind, const QByteArray &body)
{
    disconnect(socket, &QTcpSocket::readyRead, this, nullptr);
    socket->readAll();
    const QByteArray here = socket->localAddress().toString().toLatin1() + ':' + QByteArray::number(socket->localPort());
    // The page may load and reach nothing but this program.
    socket->write("HTTP/1.1 " + state + "\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n"
                  "Content-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self'; img-src 'self'; connect-src 'self' ws://" + here
                  + "; base-uri 'none'; form-action 'none'; frame-ancestors 'none'\r\n"
                  + (kind.isEmpty() ? QByteArray() : "Content-Type: " + kind + "\r\n") + "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
    socket->disconnectFromHost();
}

void Door::visited()
{
    while (QWebSocket *socket = m_talk.nextPendingConnection()) {
        auto *guest = new Guest(socket, m_code, m_key, this);
        m_guests << guest;
        connect(guest, &Guest::ended, this, [this, guest] {
            m_guests.removeOne(guest);
            guest->deleteLater();
            if (m_guest != guest)
                return;
            m_guest = nullptr;
            m_tick.stop();
            stayAwake(false);
            renew(); // For whoever has to type it again.
        });
        connect(guest, &Guest::cameIn, this, [this, guest] { letIn(guest); });
    }
}

/// What let the last one come back is worth nothing any more, also to those that knocked already.
void Door::forget()
{
    m_key.clear();
    for (Guest *guest : QList(m_guests))
        guest->keyGone();
}

void Door::letIn(Guest *guest)
{
    const bool back = guest->key() == m_key;
    // The same one, over a new connection, before the old one was missed.
    if (Guest *before = std::exchange(m_guest, guest)) {
        disconnect(before, nullptr, m_keeper, nullptr);
        disconnect(m_keeper, nullptr, before, nullptr);
        before->end(u"another"_s);
    }
    if (!back) {
        forget();
        m_isNew = true;
    }
    m_key = guest->key();
    m_guestName = guest->name();
    m_resting = false;
    // The keeper may have work left from before, and its answers are not for this one.
    QMetaObject::invokeMethod(m_keeper, &Keeper::turn, ++m_visit);
    stayAwake(true);
    renew();
}

void Door::serve()
{
    Guest *guest = m_guest;
    if (std::exchange(m_isNew, false)) {
        m_files = m_bytes = m_done = m_came = m_same = 0;
        m_what = {};
        m_left.clear();
        m_leftCount = 0;
        Q_EMIT moved();
    }
    guest->serve(m_keeper);
    connect(guest, &Guest::announced, this, [this](qint64 files, qint64 bytes) {
        // What has come over an earlier connection is not counted again by the page.
        m_files = m_done + std::max(0LL, files);
        m_bytes = m_came + std::max(0LL, bytes);
        m_resting = false;
        Q_EMIT changed();
        Q_EMIT moved();
    });
    connect(guest, &Guest::leftBehind, this, [this](int count, const QJsonArray &first) {
        m_leftCount = std::max(0, count);
        m_left.clear();
        for (qsizetype i = 0; i < std::min<qsizetype>(first.size(), 100); ++i)
            m_left << QVariantMap{{u"name"_s, first[i][u"name"].toString().left(300)}, {u"why"_s, first[i][u"why"].toString()}};
        Q_EMIT moved();
    });
    connect(guest, &Guest::rests, this, [this] {
        m_resting = true;
        Q_EMIT changed();
        Q_EMIT moved();
    });
    m_pace.clear();
    m_tick.start();
}

int Door::minutes() const
{
    if (m_resting || m_pace.size() < 6 || m_pace.last() <= m_pace.first())
        return -1;
    const double each = double(m_pace.last() - m_pace.first()) / double(m_pace.size() - 1);
    return int(std::min(double(m_bytes - m_came) / each / 60 + 1, 9999.0));
}

void Door::another()
{
    forget();
    m_guestName.clear();
    m_resting = false;
    if (m_guest)
        m_guest->end(u"another"_s);
    Q_EMIT changed();
}

void Door::stayAwake(bool awake)
{
    if (!awake) {
        m_awake = {};
        return;
    }
    // A long move takes hours without anyone pressing a key here.
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s, u"Inhibit"_s);
    call << u"sleep:idle"_s << QCoreApplication::translate("", "Move in") << QCoreApplication::translate("", "Your things are on their way") << u"block"_s;
    auto *wait = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(wait, &QDBusPendingCallWatcher::finished, this, [this, wait] {
        wait->deleteLater();
        const QDBusPendingReply<QDBusUnixFileDescriptor> reply = *wait;
        if (reply.isError())
            qWarning("This device may go to sleep: %s", qPrintable(reply.error().message()));
        else if (m_guest)
            m_awake = reply.value();
    });
}
