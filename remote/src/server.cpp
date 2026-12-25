#include "server.h"
#include "phones.h"
#include "visit.h"
#include <QDir>
#include <QFile>
#include <QNetworkInterface>
#include <QTcpSocket>
#include <QWebSocket>

using namespace Qt::StringLiterals;

// So that nobody can fill the memory. A browser alone opens six at once.
static constexpr int mostStrangers = 48, mostStrangersEach = 12, mostVisits = 16;

Server::Server(const QString &page, const QString &words, Phones *phones, Hands *hands, QObject *parent)
    : QObject(parent)
    , m_phones(phones)
    , m_hands(hands)
    , m_talk(u"crumpet-remote"_s, QWebSocketServer::NonSecureMode)
{
    for (const auto &[path, name, kind] : {std::tuple{"/", "index.html", "text/html; charset=utf-8"}, {"/remote.js", "remote.js", "text/javascript; charset=utf-8"},
                                           {"/nacl.js", "nacl.js", "text/javascript; charset=utf-8"}, {"/remote.css", "remote.css", "text/css; charset=utf-8"},
                                           {"/icon.svg", "icon.svg", "image/svg+xml"}}) {
        QFile file(page + u'/' + QLatin1StringView(name));
        if (file.open(QFile::ReadOnly))
            m_files.insert(path, {kind, file.readAll()});
        else
            qWarning("%s is missing", qPrintable(file.fileName()));
    }
    // The page asks for the one that the phone is set to.
    for (const QString &name : QDir(words).entryList({u"*.json"_s}))
        if (QFile file(words + u'/' + name); file.open(QFile::ReadOnly))
            m_files.insert("/words/" + name.toLatin1(), {"application/json; charset=utf-8", file.readAll()});
    connect(&m_door, &QTcpServer::newConnection, this, &Server::arrived);
    connect(&m_talk, &QWebSocketServer::newConnection, this, &Server::visited);
    // Cables are pulled and routers give out new addresses.
    m_look.setInterval(5000);
    m_look.setParent(this);
    m_look.setObjectName("look"); // for the test
    connect(&m_look, &QTimer::timeout, this, [this] {
        look();
        if (!m_door.isListening())
            settle();
    });
    m_renew.setInterval(10 * 60 * 1000);
    connect(&m_renew, &QTimer::timeout, this, &Server::renew);
    connect(m_phones, &Phones::changed, this, &Server::settle);
    connect(m_phones, &Phones::forgotten, this, [this](const QString &id) {
        for (Visit *visit : QList(m_visits))
            if (visit->phone() == id)
                visit->end(u"unknown"_s);
    });
    settle();
}

Server::~Server()
{
    // Before the door: what they talk through belongs to it.
    for (Visit *visit : QList(m_visits)) {
        disconnect(visit, nullptr, this, nullptr);
        delete visit;
    }
    // Those that only knocked go with the door, later than the list they would take themselves off.
    for (QTcpSocket *socket : std::as_const(m_waiting))
        disconnect(socket, nullptr, this, nullptr);
}

void Server::useOnly(const QHostAddress &address, quint16 port)
{
    m_only = address;
    m_port = port;
    m_door.close();
    settle();
}

void Server::look()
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
    const auto same = [](const decide::Net &one, const decide::Net &other) { return one.address == other.address && one.prefix == other.prefix; };
    if (std::equal(nets.begin(), nets.end(), m_nets.begin(), m_nets.end(), same))
        return;
    m_nets = nets;
    Q_EMIT changed();
}

void Server::settle()
{
    if (!m_showing && m_phones->isEmpty()) {
        m_blocked = false;
        m_door.close();
        m_look.stop();
    } else if (!m_door.isListening()) {
        look();
        m_look.start();
        const QHostAddress where = m_only.isNull() ? QHostAddress(QHostAddress::AnyIPv4) : m_only;
        // Never on another one: what a phone keeps for us, its browser gives to whoever answers at the
        // same address, and nobody keeps that one free for us tomorrow.
        m_blocked = !m_door.listen(where, m_port);
        if (m_blocked) {
            qWarning("Phones cannot connect: %s", qPrintable(m_door.errorString()));
            if (!m_phones->isEmpty() && !m_warned) {
                m_warned = true;
                QMetaObject::invokeMethod(this, &Server::taken, Qt::QueuedConnection);
            }
        } else {
            m_warned = false;
        }
    }
    Q_EMIT changed();
}

void Server::setShowing(bool showing)
{
    if (m_showing == showing)
        return;
    m_showing = showing;
    renew();
    settle();
}

void Server::renew()
{
    m_code = m_showing ? decide::newCode() : QString();
    if (m_showing)
        m_renew.start();
    else
        m_renew.stop();
    for (Visit *visit : QList(m_visits))
        visit->codeGone();
    Q_EMIT changed();
}

QString Server::address() const
{
    const QHostAddress best = decide::best(m_nets);
    return best.isNull() || !m_door.isListening() ? QString() : best.toString() + u':' + QString::number(m_door.serverPort());
}

QString Server::link() const
{
    // What comes after "#" stays in the phone: a browser never sends it.
    return address().isEmpty() || m_code.isEmpty() ? QString() : u"http://%1/#%2"_s.arg(address(), m_code);
}

QStringList Server::here() const
{
    QStringList here;
    for (const Visit *visit : m_visits)
        if (visit->isIn())
            here << visit->phone();
    return here;
}

int Server::strangers(const QHostAddress &from) const
{
    const auto counts = [&](const QHostAddress &one) { return from.isNull() || one == from; };
    return std::count_if(m_waiting.begin(), m_waiting.end(), [&](const QTcpSocket *socket) { return counts(socket->peerAddress()); })
        + std::count_if(m_visits.begin(), m_visits.end(), [&](const Visit *visit) { return !visit->isIn() && counts(visit->from()); });
}

void Server::arrived()
{
    while (QTcpSocket *socket = m_door.nextPendingConnection()) {
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        // Programs on this device are no phones. One in a sandbox may not press keys, and must not
        // get to do it this way.
        const bool own = m_only.isNull() && decide::isOwn(socket->peerAddress(), QNetworkInterface::allAddresses());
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

void Server::ask(QTcpSocket *socket)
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
        // Only for our own page, not for one from the internet that is open on the same phone.
        if (ask->path != "/talk" || ask->origin != "http://" + ask->host || m_visits.size() >= mostVisits)
            return answer(socket, "403 Forbidden");
        m_waiting.removeOne(socket);
        disconnect(socket, &QTcpSocket::disconnected, socket, nullptr);
        disconnect(socket, &QObject::destroyed, this, nullptr);
        // Qt hands over a message only once all of it is there.
        socket->setReadBufferSize(4 * Visit::partSize);
        m_talk.handleConnection(socket);
        Q_EMIT socket->readyRead();
        return;
    }
    const auto file = m_files.constFind(ask->path);
    if (file == m_files.constEnd())
        return answer(socket, "404 Not Found");
    // The phone may speak another language, and then sends people to a name that is not on the TV.
    QByteArray body = file->body;
    if (ask->path == "/")
        body.replace("data-app=\"Phone as remote\"", "data-app=\"" + tr("Phone as remote").toHtmlEscaped().toUtf8() + "\"");
    answer(socket, "200 OK", file->kind, body);
}

void Server::answer(QTcpSocket *socket, const QByteArray &state, const QByteArray &kind, const QByteArray &body)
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

void Server::visited()
{
    while (QWebSocket *socket = m_talk.nextPendingConnection()) {
        auto *visit = new Visit(socket, m_code, QString::fromUtf8(socket->request().rawHeader("User-Agent")), m_viewer, m_opens, m_phones, m_hands, this);
        m_visits << visit;
        connect(visit, &Visit::ended, this, [this, visit] {
            m_visits.removeOne(visit);
            visit->deleteLater();
            Q_EMIT changed();
        });
        connect(visit, &Visit::paired, this, [this](const QString &name) {
            renew(); // Each code lets in one phone.
            Q_EMIT paired(name);
        });
        connect(visit, &Visit::replaces, this, [this, visit](const QString &id) {
            // The TV may not have noticed yet, and half a file there takes up room.
            for (Visit *old : QList(m_visits))
                if (old != visit && old->id() == id && old->phone() == visit->phone())
                    old->end(u"silent"_s);
        });
        connect(visit, &Visit::brought, this, &Server::brought);
        connect(visit, &Visit::show, this, &Server::show);
        connect(visit, &Visit::open, this, &Server::open);
    }
}
