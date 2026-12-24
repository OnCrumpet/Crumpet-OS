#include "door.h"
#include "dlna.h"
#include "fcast.h"
#include "stage.h"
#include <QFile>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QRandomGenerator>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

static constexpr int most = 64, mostEach = 16;
static constexpr qsizetype longestHead = 16 * 1024, longestBody = 256 * 1024;
static const QHostAddress ssdpGroup(u"239.255.255.250"_s), mdnsGroup(u"224.0.0.251"_s);
static constexpr quint16 ssdpPort = 1900, mdnsPort = 5353;

Door::Door(Stage *stage, const QString &tv, const QString &id, QObject *parent)
    : QObject(parent)
    , m_stage(stage)
    , m_dlna(new Dlna(stage, tv, id, this))
    , m_fcast(new Fcast(stage, tv, this))
    , m_tv(tv)
    , m_id(id)
{
    for (QTcpServer *server : {&m_web, &m_plain})
        connect(server, &QTcpServer::newConnection, this, [this, server] { knock(server); });
    connect(&m_ssdp, &QUdpSocket::readyRead, this, &Door::searched);
    connect(&m_mdns, &QUdpSocket::readyRead, this, &Door::asked);
    // Cables are pulled and routers give out new addresses.
    m_look.setInterval(5s);
    connect(&m_look, &QTimer::timeout, this, [this] {
        m_answers = 0;
        look();
    });
    m_repeat.setInterval(5min);
    connect(&m_repeat, &QTimer::timeout, this, [this] { shout(true); });
}

Door::~Door() { shut(); }

void Door::useOnly(const QHostAddress &address)
{
    m_only = address;
    if (m_open) {
        shut();
        settle();
    }
}

void Door::setOpen(bool open)
{
    if (open == m_open)
        return;
    m_open = open;
    open ? settle() : shut();
    Q_EMIT changed();
}

void Door::look()
{
    QList<decide::Net> nets;
    if (!m_only.isNull()) {
        nets << decide::Net{m_only, 32};
    } else {
        for (const QNetworkInterface &face : QNetworkInterface::allInterfaces()) {
            // As in remote/: not what programs make up, like virtual machines and tunnels to elsewhere.
            if (!face.flags().testFlags(QNetworkInterface::IsUp | QNetworkInterface::IsRunning)
                || (face.type() != QNetworkInterface::Ethernet && face.type() != QNetworkInterface::Wifi)
                || !QFile::exists(u"/sys/class/net/%1/device"_s.arg(face.name())))
                continue;
            for (const QNetworkAddressEntry &entry : face.addressEntries())
                if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !entry.ip().isLinkLocal())
                    nets << decide::Net{entry.ip(), entry.prefixLength()};
        }
    }
    setNets(nets);
}

void Door::setNets(const QList<decide::Net> &nets)
{
    const auto same = [](const decide::Net &one, const decide::Net &other) { return one.address == other.address && one.prefix == other.prefix; };
    // On another network an address is somebody else's, and so is a yes that it was given. One that is
    // gone for a moment, as when a cable is loose, is no other network. After longer it may be, even
    // with the same address: many homes use the same ones.
    for (Known &one : m_known) {
        const bool here = std::any_of(nets.begin(), nets.end(), [&](const decide::Net &net) { return same(net, one.net); });
        if (one.here && !here)
            one.until = QDeadlineTimer(m_grace);
        one.over = !one.here && one.until.hasExpired();
        one.here = here;
    }
    if (m_known.removeIf([](const Known &one) { return one.over; }))
        m_stage->guests()->keepOnly([this](const QHostAddress &who) {
            return std::any_of(m_known.begin(), m_known.end(), [&](const Known &one) { return decide::isNear(who, {one.net}); });
        });
    for (const decide::Net &net : nets)
        if (std::none_of(m_known.begin(), m_known.end(), [&](const Known &one) { return same(net, one.net); }))
            m_known << Known{net, true, {}};
    if (std::equal(nets.begin(), nets.end(), m_nets.begin(), m_nets.end(), same))
        return;
    m_nets = nets;
    m_stage->setOwn(QNetworkInterface::allAddresses());
    if (m_only.isNull()) {
        for (const QNetworkInterface &face : QNetworkInterface::allInterfaces()) {
            const auto entries = face.addressEntries();
            if (std::any_of(entries.begin(), entries.end(), [&](const QNetworkAddressEntry &entry) { return std::any_of(m_nets.begin(), m_nets.end(), [&](const decide::Net &net) { return net.address == entry.ip(); }); })) {
                m_ssdp.joinMulticastGroup(ssdpGroup, face);
                m_mdns.joinMulticastGroup(mdnsGroup, face);
            }
        }
        shout(true);
    }
    Q_EMIT changed();
}

void Door::settle()
{
    const QHostAddress where = m_only.isNull() ? QHostAddress(QHostAddress::AnyIPv4) : m_only;
    if (!m_web.listen(where) || (!m_plain.listen(where, Fcast::usualPort) && !m_plain.listen(where)))
        qWarning("Nobody can cast: %s", qPrintable(m_web.errorString() + m_plain.errorString()));
    if (m_only.isNull()) {
        // Others on this device may listen there too.
        const auto shared = QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint;
        if (!m_ssdp.bind(QHostAddress::AnyIPv4, ssdpPort, shared) || !m_mdns.bind(QHostAddress::AnyIPv4, mdnsPort, shared))
            qWarning("This device cannot be found: %s", qPrintable(m_ssdp.errorString() + m_mdns.errorString()));
        for (QUdpSocket *socket : {&m_ssdp, &m_mdns})
            socket->setSocketOption(QAbstractSocket::MulticastLoopbackOption, 0);
        m_ssdp.setSocketOption(QAbstractSocket::MulticastTtlOption, 2);
    }
    m_nets.clear();
    look();
    m_look.start();
    m_repeat.start();
}

void Door::shut()
{
    if (m_web.isListening() && m_only.isNull())
        shout(false);
    m_look.stop();
    m_repeat.stop();
    m_web.close();
    m_plain.close();
    m_ssdp.close();
    m_mdns.close();
    for (QTcpSocket *socket : QList(m_in))
        socket->abort();
    m_dlna->sendAway();
    m_fcast->sendAway();
}

QString Door::address() const
{
    const QHostAddress best = decide::best(m_nets);
    return best.isNull() || !m_web.isListening() ? QString() : best.toString();
}

bool Door::mayIn(const QHostAddress &who) const
{
    // Programs on this device are no guests either, except to try a change.
    return decide::isNear(who, m_nets) && (!m_only.isNull() || !rules::isSelf(who, QNetworkInterface::allAddresses()));
}

QHostAddress Door::oursFor(const QHostAddress &who) const
{
    for (const decide::Net &net : m_nets)
        if (decide::isNear(who, {net}))
            return net.address;
    return {};
}

void Door::knock(QTcpServer *server)
{
    while (QTcpSocket *socket = server->nextPendingConnection()) {
        const QHostAddress who = socket->peerAddress();
        const auto same = std::count_if(m_in.begin(), m_in.end(), [&](const QTcpSocket *one) { return one->peerAddress() == who; });
        if (!mayIn(who) || m_in.size() >= most || same >= mostEach) {
            socket->abort();
            socket->deleteLater();
            continue;
        }
        m_in << socket;
        connect(socket, &QObject::destroyed, this, [this, socket] { m_in.removeOne(socket); });
        if (server == &m_plain) {
            m_fcast->take(socket);
            continue;
        }
        socket->setReadBufferSize(64 * 1024);
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { readWeb(socket); });
        // For all of it, however slowly it trickles in.
        QTimer::singleShot(15s, socket, [socket] { socket->abort(); });
    }
}

void Door::readWeb(QTcpSocket *socket)
{
    QByteArray all = socket->property("all").toByteArray() + socket->readAll();
    const auto end = [&](const QByteArray &answer) {
        disconnect(socket, &QTcpSocket::readyRead, this, nullptr);
        socket->write(answer);
        socket->disconnectFromHost();
    };
    const qsizetype head = all.indexOf("\r\n\r\n");
    if (head > longestHead || (head < 0 && all.size() > longestHead))
        return end("HTTP/1.1 431 Request Header Fields Too Large\r\nConnection: close\r\n\r\n");
    if (head < 0) {
        socket->setProperty("all", all);
        return;
    }
    const QList<QByteArray> lines = all.first(head).split('\n');
    const QList<QByteArray> first = lines.first().trimmed().split(' ');
    Dlna::Asked asked;
    bool good = first.size() == 3 && first[2].startsWith("HTTP/1.") && first[1].startsWith('/');
    for (const QByteArray &line : lines.sliced(1)) {
        const qsizetype colon = line.indexOf(':');
        const QByteArray name = colon > 0 ? line.first(colon).trimmed().toLower() : QByteArray();
        good = good && !name.isEmpty() && !asked.headers.contains(name);
        asked.headers.insert(name, line.sliced(colon + 1).trimmed());
    }
    bool number = true;
    const qsizetype size = asked.headers.contains("content-length") ? asked.headers.value("content-length").toLongLong(&number) : 0;
    // A page from elsewhere can give this device a name of its own. Real senders use its address.
    if (!good || !number || size < 0 || size > longestBody || asked.headers.contains("transfer-encoding")
        || !decide::isOurs(asked.headers.value("host"), m_nets, m_web.serverPort()))
        return end("HTTP/1.1 400 Bad Request\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
    if (all.size() < head + 4 + size) {
        if (asked.headers.value("expect").toLower() == "100-continue" && !socket->property("told").toBool()) {
            socket->setProperty("told", true);
            socket->write("HTTP/1.1 100 Continue\r\n\r\n");
        }
        socket->setProperty("all", all);
        return;
    }
    asked.method = first[0];
    asked.path = first[1].split('?').first();
    asked.body = all.sliced(head + 4, size);
    end(m_dlna->answer(asked, socket->peerAddress()));
}

// --- Being found

QByteArray Door::notice(const QString &kind, const QHostAddress &here, bool there, bool answer) const
{
    const QString own = u"uuid:"_s + m_id;
    const QByteArray usn = (kind == own ? own : own + u"::"_s + kind).toLatin1();
    QByteArray text = answer ? QByteArray("HTTP/1.1 200 OK\r\nEXT:\r\nST: ") : QByteArray("NOTIFY * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nNTS: ") + (there ? "ssdp:alive" : "ssdp:byebye") + "\r\nNT: ";
    text += kind.toLatin1() + "\r\nUSN: " + usn + "\r\n";
    if (there)
        text += "LOCATION: http://" + here.toString().toLatin1() + ':' + QByteArray::number(m_web.serverPort()) + "/device.xml\r\nCACHE-CONTROL: max-age=1800\r\nSERVER: Linux UPnP/1.0 CrumpetCast/1\r\n";
    return text + "\r\n";
}

void Door::shout(bool there)
{
    const QByteArray host = "crumpet-" + m_id.first(8).toLatin1();
    for (const QNetworkInterface &face : QNetworkInterface::allInterfaces())
        for (const QNetworkAddressEntry &entry : face.addressEntries())
            if (std::any_of(m_nets.begin(), m_nets.end(), [&](const decide::Net &net) { return net.address == entry.ip(); })) {
                m_ssdp.setMulticastInterface(face);
                m_mdns.setMulticastInterface(face);
                for (const QString &kind : Dlna::kinds(m_id))
                    m_ssdp.writeDatagram(notice(kind, entry.ip(), there, false), ssdpGroup, ssdpPort);
                m_mdns.writeDatagram(rules::whereToFind(m_tv, host, entry.ip(), m_plain.serverPort(), there ? 120 : 0), mdnsGroup, mdnsPort);
            }
}

void Door::searched()
{
    while (m_ssdp.hasPendingDatagrams()) {
        const QNetworkDatagram one = m_ssdp.receiveDatagram(2048);
        const QHostAddress who = one.senderAddress(), here = oursFor(who);
        if (!one.data().startsWith("M-SEARCH ") || !mayIn(who) || here.isNull())
            continue;
        QString wanted;
        for (const QByteArray &line : one.data().split('\n'))
            if (line.trimmed().toLower().startsWith("st:"))
                wanted = QString::fromLatin1(line.trimmed().sliced(3).trimmed());
        for (const QString &kind : Dlna::kinds(m_id)) {
            // No more than a house full of people would ask for in five seconds.
            if ((wanted != "ssdp:all"_L1 && wanted != kind) || ++m_answers > 300)
                continue;
            const QByteArray answer = notice(kind, here, true, true);
            // Not all devices of a network at the same moment.
            QTimer::singleShot(QRandomGenerator::global()->bounded(20, 400), &m_ssdp, [this, answer, who, port = quint16(one.senderPort())] { m_ssdp.writeDatagram(answer, who, port); });
        }
    }
}

void Door::asked()
{
    while (m_mdns.hasPendingDatagrams()) {
        const QNetworkDatagram one = m_mdns.receiveDatagram(9000);
        const QHostAddress who = one.senderAddress(), here = oursFor(who);
        if (!mayIn(who) || here.isNull())
            continue;
        const QByteArray host = "crumpet-" + m_id.first(8).toLatin1();
        const auto questions = rules::readQuestions(one.data());
        const bool us = std::any_of(questions.begin(), questions.end(), [&](const rules::Question &question) {
            return question.name == "_fcast._tcp.local" || question.name == host + ".local" || question.name == m_tv.toUtf8().toLower() + "._fcast._tcp.local";
        });
        if (!us || ++m_answers > 300)
            continue;
        const QByteArray answer = rules::whereToFind(m_tv, host, here, m_plain.serverPort(), 120);
        // A simple one asks from a port of its own and wants to hear it there.
        if (one.senderPort() != mdnsPort) {
            m_mdns.writeDatagram(answer, who, quint16(one.senderPort()));
            continue;
        }
        for (const QNetworkInterface &face : QNetworkInterface::allInterfaces())
            for (const QNetworkAddressEntry &entry : face.addressEntries())
                if (entry.ip() == here) {
                    m_mdns.setMulticastInterface(face);
                    m_mdns.writeDatagram(answer, mdnsGroup, mdnsPort);
                }
    }
}
