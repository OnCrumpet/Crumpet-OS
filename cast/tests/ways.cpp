// Senders that ask in the ways of DLNA and FCast, over a real connection. The one at the TV and
// what shows the film are played by the test.
#include "dlna.h"
#include "door.h"
#include "fcast.h"
#include "kids.h"
#include "stage.h"
#include <QStandardPaths>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QNetworkInterface>
#include <QProcess>
#include <QSignalSpy>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>
#include <csignal>
#include <ranges>
#include <unistd.h>
using namespace Qt::StringLiterals;

/// In place of mpv: writes down what it is told.
struct Pretend : Player {
    Pretend() : Player(u"keys"_s, {}) { }
    bool begin(const Item &) override { ++started; return true; }
    void say(const QJsonArray &what) override { told << QString::fromUtf8(QJsonDocument(what).toJson(QJsonDocument::Compact)); }
    void event(const char *json) { hear(QJsonDocument::fromJson(json).object()); }
    void press(const char *word)
    {
        told.clear();
        hear({{u"event"_s, u"client-message"_s}, {u"args"_s, QJsonArray{QString::fromLatin1(word)}}});
    }
    void seen() { event(R"({"event":"start-file"})"); event(R"({"event":"playback-restart"})"); }
    using Player::ended;
    bool wasTold(const QString &part) const { return told.filter(part).size() > 0; }
    QStringList told;
    int started = 0;
};

struct Home {
    QTemporaryDir folder;
    QLocalServer family;
    QByteArray who = "grown", lent;
    bool answers = true;
    QJsonValue phone; // as the service remembers it, see family.py
    QByteArray named; // the time it was let in
    QString only; // the child's own phone, if it has one
    Kids kids;
    Guests guests;
    Pretend player;
    Stage stage;
    Door door;
    QString trouble;

    QByteArray answerTo(const QByteArray &line)
    {
        const QJsonObject asked = QJsonDocument::fromJson(line).object();
        QJsonObject now{{u"who"_s, who == "null" ? QJsonValue() : QJsonValue(QString::fromLatin1(who))}, {u"children"_s, QJsonArray()}};
        if (std::exchange(named, lent) != lent)
            phone = {};
        if (asked[u"do"] == u"take"_s) {
            const QString one = asked[u"phone"].toString();
            if (asked[u"lent"].toString().toLatin1() != lent || lent.isEmpty() || (!one.isEmpty() && (only.isEmpty() ? phone.isString() && phone != one : only != one)))
                now[u"error"] = u"No"_s;
            else if (!one.isEmpty() || phone.isString())
                phone = one;
        }
        if (!lent.isEmpty()) {
            now[u"lent"] = QString::fromLatin1(lent);
            now[u"phone"] = phone;
            now[u"only"] = !only.isEmpty();
        }
        return QJsonDocument(now).toJson(QJsonDocument::Compact) + '\n';
    }

    explicit Home(bool children = false)
        : kids(folder.filePath(u"family"_s)), guests(&kids), stage(&guests, &player, &kids), door(&stage, u"Den"_s, u"12345678-aaaa"_s)
    {
        if (children) {
            family.listen(folder.filePath(u"family"_s));
            QObject::connect(&family, &QLocalServer::newConnection, &family, [this] {
                QLocalSocket *line = family.nextPendingConnection();
                QObject::connect(line, &QLocalSocket::readyRead, line, [this, line] {
                    if (answers)
                        line->write(answerTo(line->readLine()));
                    else
                        line->abort();
                });
            });
        }
        door.useOnly(QHostAddress::LocalHost);
        door.setOpen(true);
    }
};

struct Fsender {
    QTcpSocket socket;
    QList<std::pair<int, QJsonObject>> heard;
    explicit Fsender(quint16 port, int version = 3)
    {
        QObject::connect(&socket, &QTcpSocket::readyRead, &socket, [this] {
            while (socket.bytesAvailable() >= 5) {
                const quint32 size = qFromLittleEndian<quint32>(socket.peek(4).constData());
                if (socket.bytesAvailable() < 4 + size)
                    return;
                const QByteArray all = socket.read(4 + size);
                heard << std::pair{int(all[4]), QJsonDocument::fromJson(all.sliced(5)).object()};
            }
        });
        socket.connectToHost(QHostAddress::LocalHost, port);
        say(11, QJsonObject{{u"version"_s, version}});
        if (version >= 3)
            say(14, QJsonObject{{u"displayName"_s, u"Priya's phone"_s}});
    }
    void say(int op, const QJsonObject &what = {})
    {
        const QByteArray body = what.isEmpty() ? QByteArray() : QJsonDocument(what).toJson();
        QByteArray head(5, 0);
        qToLittleEndian(quint32(body.size() + 1), head.data());
        head[4] = char(op);
        socket.write(head + body);
    }
    void film(const QString &url = u"http://192.0.2.7/film.mp4"_s) { say(1, {{u"container"_s, u"video/mp4"_s}, {u"url"_s, url}, {u"metadata"_s, QJsonObject{{u"title"_s, u"Sea"_s}}}}); }
    QJsonObject last(int op) const
    {
        for (auto one = heard.crbegin(); one != heard.crend(); ++one)
            if (one->first == op)
                return one->second;
        return {};
    }
};

static QByteArray web(quint16 port, const QByteArray &start, const QByteArray &body = {}, QByteArray host = {})
{
    QTcpSocket socket;
    socket.connectToHost(QHostAddress::LocalHost, port);
    if (host.isEmpty())
        host = "127.0.0.1:" + QByteArray::number(port);
    socket.write(start.split('\n').first() + " HTTP/1.1\r\nHost: " + host + "\r\n" + start.mid(start.indexOf('\n') < 0 ? start.size() : start.indexOf('\n') + 1).replace("\n", "\r\n")
                 + "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
    QSignalSpy gone(&socket, &QTcpSocket::disconnected);
    if (socket.state() != QAbstractSocket::UnconnectedState || !gone.isEmpty())
        gone.wait(5000);
    return socket.readAll();
}

static QByteArray ask(quint16 port, const QByteArray &service, const QByteArray &name, const QByteArray &with = {})
{
    const QByteArray instance = service == "ConnectionManager" ? "" : "<InstanceID>0</InstanceID>";
    return web(port, "POST /control/" + service + "\nSOAPACTION: \"x\"\n",
               "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\"><s:Body><u:" + name + " xmlns:u=\"urn:schemas-upnp-org:service:" + service + ":1\">" + instance + with + "</u:" + name + "></s:Body></s:Envelope>");
}
static QByteArray choose(quint16 port, const QByteArray &url = "http://192.0.2.7/a.mp4") { return ask(port, "AVTransport", "SetAVTransportURI", "<CurrentURI>" + url + "</CurrentURI><CurrentURIMetaData></CurrentURIMetaData>"); }
static QByteArray play(quint16 port) { return ask(port, "AVTransport", "Play", "<Speed>1</Speed>"); }
static QByteArray stateOf(quint16 port)
{
    const QByteArray all = ask(port, "AVTransport", "GetTransportInfo"), tag = "<CurrentTransportState>";
    return all.contains(tag) ? all.sliced(all.indexOf(tag) + tag.size()).split('<').first() : QByteArray();
}

class Ways : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void nothingUnasked()
    {
        Home home;
        Fsender phone(home.door.fcastPort());
        phone.film();
        QTRY_COMPARE(home.guests.asking(), u"Priya's phone"_s);
        QCOMPARE(home.guests.askingFrom(), u"127.0.0.1"_s);
        QCOMPARE(home.player.started, 0);
        // Nor can it steer or see what others show.
        phone.say(8, {{u"volume"_s, 0.1}});
        phone.say(12);
        QTRY_VERIFY(std::any_of(phone.heard.begin(), phone.heard.end(), [](const auto &one) { return one.first == 13; }));
        QCOMPARE(home.player.volume(), 1.0);
        home.guests.answer(true);
        QCOMPARE(home.player.started, 1);
        QVERIFY(home.player.wasTold(u"http://192.0.2.7/film.mp4"_s));
        QVERIFY(home.player.wasTold(u"[\"set_property\",\"title\",\"$>Sea\"]"_s)); // For the home screen.
        home.player.seen();
        QTRY_COMPARE(phone.last(6)[u"state"].toInt(), 1);
        phone.say(8, {{u"volume"_s, 0.25}});
        QTRY_COMPARE(home.player.volume(), 0.25);
        // The next one needs no question.
        phone.film(u"http://192.0.2.7/second.mp4"_s);
        QTRY_VERIFY(home.player.wasTold(u"second.mp4"_s));
        QVERIFY(home.guests.asking().isEmpty());
        // Until everyone is asked about again. That also ends what is shown.
        home.guests.forget();
        QVERIFY(!home.stage.busy());
        phone.film();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
    }

    void refused()
    {
        Home home;
        Fsender phone(home.door.fcastPort(), 2);
        phone.film();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(false);
        QTRY_VERIFY(phone.last(9)[u"message"].toString().contains(u"said no"_s));
        // It does not get to ask again and again.
        phone.heard.clear();
        phone.film();
        QTRY_VERIFY(phone.last(9)[u"message"].toString().contains(u"said no"_s));
        QVERIFY(home.guests.asking().isEmpty());
        QCOMPARE(home.player.started, 0);
    }

    void nobodyAnswers()
    {
        Home home;
        Fsender phone(home.door.fcastPort());
        phone.film();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        auto *waits = home.guests.findChild<QTimer *>(u"waits"_s);
        QVERIFY(waits->isActive());
        waits->start(1);
        QTRY_VERIFY(phone.last(9)[u"message"].toString().contains(u"Nobody"_s));
        QCOMPARE(home.player.started, 0);
        waits->setInterval(60000);
        phone.film(); // That was no answer, so it may ask again.
        QTRY_VERIFY(!home.guests.asking().isEmpty());
    }

    void children()
    {
        for (const char *who : {"c1", "null"}) {
            Home home(true);
            home.who = who;
            // The question must not even flash up in front of the child.
            QSignalSpy asked(&home.guests, &Guests::asks);
            Fsender phone(home.door.fcastPort());
            phone.film();
            QTRY_VERIFY(phone.last(9)[u"message"].toString().contains(u"child"_s));
            QCOMPARE(asked.size(), 0);
        }
        Home home(true);
        Fsender phone(home.door.fcastPort());
        phone.film();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        QTRY_COMPARE(home.player.started, 1); // The service was asked once more.
        home.player.seen();
        QVERIFY(home.stage.busy());
        // The child gets the remote while the film goes on. mpv says many times a second how far it is.
        QTimer goes;
        connect(&goes, &QTimer::timeout, &goes, [&home, at = 0.0]() mutable { home.player.event(QByteArray("{\"event\":\"property-change\",\"name\":\"time-pos\",\"data\":" + QByteArray::number(at += 0.1) + '}')); });
        goes.start(100);
        home.who = "c1";
        QTRY_VERIFY_WITH_TIMEOUT(!home.stage.busy(), 8000);
        QCOMPARE(home.guests.allowed(), 0);
        // No answer is no yes.
        Home broken(true);
        broken.answers = false;
        Fsender other(broken.door.fcastPort());
        other.film();
        QTRY_VERIFY(other.last(9)[u"message"].toString().contains(u"child"_s));
        // Nor is a service that is gone, on a system that has one.
        QTemporaryDir folder;
        Kids gone(folder.filePath(u"none"_s), folder.path()), never(folder.filePath(u"none"_s), folder.filePath(u"neither"_s));
        bool child = false, noChild = true;
        gone.ask([&child](bool is) { child = is; });
        never.ask([&noChild](bool is) { noChild = is; });
        QTRY_VERIFY(child);
        QVERIFY(!noChild);
    }

    /// The question names one of them, so the answer must be about that one.
    void twoAtOnce()
    {
        Home home;
        Fsender phone(home.door.fcastPort());
        phone.film(u"http://192.0.2.7/first.mp4"_s);
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        QString why;
        Item item;
        item.url = QUrl(u"http://192.0.2.7/second.mp4"_s);
        item.mime = u"video/mp4"_s;
        home.stage.show({QHostAddress(u"192.0.2.9"_s), u"Another"_s}, {item}, 0, [&why](const QString &said) { why = said; });
        QTRY_VERIFY(why.contains(u"someone else"_s));
        QCOMPARE(home.guests.askingFrom(), u"127.0.0.1"_s);
        home.guests.answer(true);
        QVERIFY(home.player.wasTold(u"first.mp4"_s) && !home.player.wasTold(u"second.mp4"_s));
        QVERIFY(!home.guests.knows(QHostAddress(u"192.0.2.9"_s)));
    }

    void onlyFromHere()
    {
        Home home;
        for (const quint16 port : {home.door.fcastPort(), home.door.dlnaPort()}) {
            // On this device, but another address than the one network of this test has.
            QTcpSocket stranger;
            QVERIFY(stranger.bind(QHostAddress(u"127.0.0.2"_s)));
            QByteArray heard;
            connect(&stranger, &QTcpSocket::readyRead, &stranger, [&] { heard += stranger.readAll(); });
            stranger.connectToHost(QHostAddress::LocalHost, port);
            stranger.write("GET /device.xml HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(port) + "\r\n\r\n");
            QTRY_COMPARE(stranger.state(), QAbstractSocket::UnconnectedState);
            QVERIFY(heard.isEmpty());
        }
    }

    void otherNetwork()
    {
        Home home;
        const QHostAddress who(u"192.0.2.9"_s);
        const QList<decide::Net> flat{{QHostAddress(u"192.0.2.1"_s), 24}}, cafe{{QHostAddress(u"198.51.100.1"_s), 24}};
        home.door.setGrace(std::chrono::milliseconds(200));
        home.door.setNets(flat);
        home.guests.ask({who, u"Phone"_s}, [](const QString &) {});
        home.guests.answer(true);
        // The cable was loose.
        home.door.setNets({});
        home.door.setNets(flat);
        QVERIFY(home.guests.knows(who));
        const auto film = [&] {
            Item item;
            item.url = QUrl(u"http://192.0.2.7/a.mp4"_s);
            home.stage.show({who, u"Phone"_s}, {item}, 0, [](const QString &) {});
            home.guests.answer(true);
            home.player.seen();
            return home.stage.busy();
        };
        // After longer it may be another house, also with the same address. The film ends too.
        QVERIFY(film());
        home.door.setNets({});
        QTest::qWait(250);
        home.door.setNets(flat);
        QVERIFY(!home.guests.knows(who) && !home.stage.busy());
        QVERIFY(film());
        home.door.setNets({});
        QVERIFY(home.stage.busy());
        QTest::qWait(250);
        home.door.setNets({});
        QVERIFY(!home.stage.busy());
        home.door.setNets(flat);
        // Another one at once, that uses the same range or not.
        const QList<decide::Net> neighbour{{QHostAddress(u"192.0.2.77"_s), 24}};
        for (const auto &next : {neighbour, cafe, flat + cafe}) {
            home.door.setNets(flat);
            QVERIFY(film());
            home.door.setNets({});
            home.door.setNets(next);
            QVERIFY(!home.guests.knows(who) && !home.stage.busy());
            home.door.setNets(flat);
            QVERIFY(film());
            home.door.setNets(next);
            QVERIFY(!home.guests.knows(who) && !home.stage.busy());
        }
        // Nor does a question from the other network stay up.
        home.guests.ask({who, u"Phone"_s}, [](const QString &) {});
        QVERIFY(!home.guests.asking().isEmpty());
        home.door.setNets(flat);
        QVERIFY(home.guests.asking().isEmpty());
    }

    /// A grown-up lets one phone show something to a child, and leaves.
    /// The tablet that a grown-up allowed for good is let in, and nobody is asked about any other.
    void theirOwn()
    {
        Home home(true);
        home.who = "c1";
        home.lent = "one";
        home.only = u"192.0.2.7"_s;
        QSignalSpy asked(&home.guests, &Guests::asks);
        const auto ask = [&home](const QString &from) {
            auto why = std::make_shared<QString>(u"-"_s);
            home.guests.ask({QHostAddress(from), u"A phone"_s}, [why](const QString &said) { *why = said; });
            return why;
        };
        const auto other = ask(u"192.0.2.8"_s);
        QTRY_VERIFY(other->contains(u"child"_s));
        QCOMPARE(home.guests.allowed(), 0);
        const auto own = ask(u"192.0.2.7"_s);
        QTRY_COMPARE(*own, QString());
        QCOMPARE(home.guests.allowed(), 1);
        const auto after = ask(u"192.0.2.8"_s);
        QTRY_VERIFY(after->contains(u"child"_s));
        QVERIFY(!home.guests.knows(QHostAddress(u"192.0.2.8"_s)));
        QCOMPARE(asked.size(), 0);
        // It is known by more than its address, so it may come with another one.
        home.only = u"192.0.2.9"_s;
        const auto moved = ask(u"192.0.2.9"_s);
        QTRY_COMPARE(*moved, QString());
        QVERIFY(!home.guests.knows(QHostAddress(u"192.0.2.7"_s)));
        // It stopped before the service had answered.
        home.guests.forget();
        const auto stopped = ask(u"192.0.2.9"_s);
        QObject once;
        connect(&home.guests, &Guests::changed, &once, [&] { home.guests.withdraw(QHostAddress(u"192.0.2.9"_s)); });
        QTRY_VERIFY(stopped->contains(u"Something else"_s));
        // Another one, with the PIN: that is asked about as ever.
        home.only.clear();
        home.lent = "two";
        ask(u"192.0.2.8"_s);
        QTRY_COMPARE(asked.size(), 1);
    }
    void lentToAChild()
    {
        const auto ask = [](Home &home, const char *from) {
            auto why = std::make_shared<QString>(u"-"_s);
            Item item;
            item.url = QUrl(u"http://192.0.2.7/film.mp4"_s);
            item.mime = u"video/mp4"_s;
            home.stage.show({QHostAddress(QString::fromLatin1(from)), u"A phone"_s}, {item}, 0, [why](const QString &said) { *why = said; });
            return why;
        };
        Home home(true);
        const auto before = ask(home, "192.0.2.5");
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        QTRY_COMPARE(*before, QString());
        // Whom the grown-up let in for themselves has to ask again.
        home.who = "c1";
        home.lent = "one";
        const auto again = ask(home, "192.0.2.5");
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        QVERIFY(home.guests.lent());
        QCOMPARE(home.guests.allowed(), 0);
        home.guests.answer(false);
        QTRY_VERIFY(again->contains(u"said no"_s));
        // A no is none that was let in.
        const auto theirs = ask(home, "192.0.2.7");
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        QTRY_COMPARE(*theirs, QString());
        home.player.seen();
        // By now the child would be the one who says yes.
        QSignalSpy asked(&home.guests, &Guests::asks);
        const auto second = ask(home, "192.0.2.8");
        QTRY_VERIFY(second->contains(u"child"_s));
        QCOMPARE(asked.size(), 0);
        QVERIFY(home.stage.busy());
        const auto next = ask(home, "192.0.2.7");
        QTRY_COMPARE(*next, QString());
        // Nor does it help to take back the yes.
        home.guests.forget();
        const auto third = ask(home, "192.0.2.8");
        QTRY_VERIFY(third->contains(u"child"_s));
        // Casting was closed and opened again meanwhile, and the child is alone with it.
        {
            Kids kids(home.folder.filePath(u"family"_s));
            Guests later(&kids);
            QSignalSpy asks(&later, &Guests::asks);
            QString other = u"-"_s, same = u"-"_s;
            later.ask({QHostAddress(u"192.0.2.8"_s), u"A phone"_s}, [&](const QString &why) { other = why; });
            QTRY_VERIFY(other.contains(u"child"_s));
            later.ask({QHostAddress(u"192.0.2.7"_s), u"A phone"_s}, [&](const QString &why) { same = why; });
            QTRY_COMPARE(same, QString());
            QCOMPARE(asks.size(), 0);
        }
        // Nor does it help to keep the service from answering for a moment.
        home.answers = false;
        const auto silent = ask(home, "192.0.2.7");
        QTRY_VERIFY(silent->contains(u"child"_s));
        QVERIFY(!home.guests.lent());
        home.answers = true;
        const auto after = ask(home, "192.0.2.8");
        QTRY_VERIFY(after->contains(u"child"_s));
        const auto still = ask(home, "192.0.2.7");
        QTRY_COMPARE(*still, QString());
        // On another network that address is somebody else's.
        const QList<decide::Net> flat{{QHostAddress(u"192.0.2.1"_s), 24}}, cafe{{QHostAddress(u"198.51.100.1"_s), 24}};
        home.answers = false;
        {
            // One of its own, since a door looks at the real networks every few seconds and ends the film.
            Door street(&home.stage, u"Den"_s, u"12345678-aaaa"_s);
            street.setNets(flat);
            street.setNets(cafe);
        }
        const auto unheard = ask(home, "192.0.2.7");
        QTRY_VERIFY(unheard->contains(u"child"_s));
        QCOMPARE(home.phone.toString(), u"192.0.2.7"_s);
        home.answers = true;
        const auto heard = ask(home, "192.0.2.7");
        QTRY_VERIFY(heard->contains(u"child"_s));
        QTRY_VERIFY(home.phone.toString(u"-"_s).isEmpty());
        const auto elsewhere = ask(home, "192.0.2.7");
        QTRY_VERIFY(elsewhere->contains(u"child"_s));
        QCOMPARE(asked.size(), 0);
        // Another time, another phone.
        home.lent = "two";
        const auto fourth = ask(home, "192.0.2.8");
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        QTRY_COMPARE(*fourth, QString());
        home.player.seen();
        // It ends by itself, also in the middle of a film.
        home.lent = "";
        QTRY_VERIFY_WITH_TIMEOUT(!home.stage.busy(), 8000);
        QCOMPARE(home.guests.allowed(), 0);
        QVERIFY(!home.guests.lent());
        // The yes counts only once it is remembered.
        home.lent = "last";
        const auto fifth = ask(home, "192.0.2.8");
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.phone = u"192.0.2.9"_s;
        home.guests.answer(true);
        QTRY_VERIFY(fifth->contains(u"child"_s));
        QCOMPARE(home.guests.allowed(), 0);
        // Nobody has said who is there: that is no child to whom something is lent.
        home.who = "null";
        home.lent = "three";
        const auto nobody = ask(home, "192.0.2.9");
        QTRY_VERIFY(nobody->contains(u"child"_s));
    }

    /// The TV went to another network, and the service was told late or not at all.
    void movedAndLent()
    {
        Home home(true);
        const QHostAddress who(u"192.0.2.7"_s);
        const auto ask = [&] {
            auto why = std::make_shared<QString>(u"-"_s);
            home.guests.ask({who, u"A phone"_s}, [why](const QString &said) { *why = said; });
            return why;
        };
        // While a grown-up had it. That says nothing about who is let in for a child afterwards.
        const auto grown = ask();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.moved();
        QTRY_VERIFY(grown->contains(u"Nobody"_s));
        home.who = "c1";
        home.lent = "one";
        const auto first = ask();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        QTRY_COMPARE(*first, QString());
        home.guests.forget();
        const auto again = ask();
        QTRY_COMPARE(*again, QString());
        // While the service was silent. It hears of it as soon as it answers, whoever asks.
        home.answers = false;
        home.guests.moved();
        QTRY_VERIFY(!home.guests.lent());
        QCOMPARE(home.phone.toString(), u"192.0.2.7"_s);
        home.answers = true;
        home.kids.ask([](bool) {});
        QTRY_COMPARE(home.phone.toString(u"-"_s), QString());
        // Where no children are known, no child has come.
        Home alone;
        QSignalSpy came(&alone.kids, &Kids::came);
        alone.guests.moved();
        QTest::qWait(100);
        QCOMPARE(came.size(), 0);
    }

    /// The question came while a grown-up had the TV. The OK is a child's.
    void childAnswers()
    {
        Home home(true);
        Fsender phone(home.door.fcastPort());
        phone.film();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.who = "c1";
        home.guests.answer(true);
        QTRY_VERIFY(phone.last(9)[u"message"].toString().contains(u"child"_s));
        QVERIFY(home.guests.asking().isEmpty());
        QCOMPARE(home.player.started, 0);
    }

    void tooMany()
    {
        Home home;
        std::vector<std::unique_ptr<QTcpSocket>> all;
        for (int i = 0; i < 20; ++i) {
            all.push_back(std::make_unique<QTcpSocket>());
            all.back()->connectToHost(QHostAddress::LocalHost, home.door.fcastPort());
        }
        const auto open = [&all] { return std::count_if(all.begin(), all.end(), [](const auto &one) { return one->state() == QAbstractSocket::ConnectedState && one->bytesAvailable() > 0; }); };
        QTRY_COMPARE(open(), 16);
        QTest::qWait(100);
        QCOMPARE(open(), 16);
    }

    /// Nothing is fetched from the TV's own address in the house.
    void notFromItself()
    {
        QHostAddress own;
        for (const QHostAddress &one : QNetworkInterface::allAddresses())
            if (!one.isLoopback() && one.protocol() == QAbstractSocket::IPv4Protocol)
                own = one;
        if (own.isNull())
            QSKIP("There is no address besides 127.0.0.1 here");
        Home home;
        Fsender phone(home.door.fcastPort());
        phone.film(u"http://%1/film.mp4"_s.arg(own.toString()));
        QTRY_VERIFY(phone.last(9)[u"message"].toString().contains(u"cannot fetch"_s));
    }

    void howLong()
    {
        Home home;
        home.guests.setTimes(std::chrono::milliseconds(600), std::chrono::milliseconds(300), std::chrono::minutes(1));
        Fsender phone(home.door.fcastPort());
        phone.film();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(false);
        phone.film();
        QTRY_COMPARE(phone.heard.count(std::pair{9, QJsonObject{{u"message"_s, u"Someone at the TV said no."_s}}}), 2);
        QTest::qWait(350);
        phone.film(); // Now it is asked about again.
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        home.player.seen();
        // A long film is no absence.
        const QHostAddress who(QHostAddress::LocalHost);
        for (int i = 0; i < 10; ++i) {
            QTest::qWait(100);
            home.player.event(R"({"event":"property-change","name":"time-pos","data":5})");
        }
        QVERIFY(home.guests.knows(who));
        home.stage.finish();
        QTRY_VERIFY_WITH_TIMEOUT(!home.guests.knows(who), 2000);
        phone.film();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
    }

    /// After the end, the phone can start it again, but a child may be there by now.
    void onceMore()
    {
        Home home(true);
        Fsender phone(home.door.fcastPort());
        phone.film();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        QTRY_COMPARE(home.player.started, 1); // The service was asked once more.
        home.player.seen();
        home.player.event(R"({"event":"end-file","reason":"eof"})");
        QVERIFY(!home.stage.busy());
        home.player.told.clear();
        home.who = "c1";
        phone.say(16, {{u"itemIndex"_s, 0}});
        QTRY_COMPARE(home.guests.allowed(), 0);
        QVERIFY(!home.player.wasTold(u"loadfile"_s));
    }

    void neverStarts()
    {
        Home home;
        Fsender phone(home.door.fcastPort());
        phone.film();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        auto *starts = home.player.findChild<QTimer *>(u"starts"_s);
        QVERIFY(starts->isActive());
        // Long enough for a slow device whose player starts for the first time.
        QVERIFY(starts->interval() >= 120000);
        starts->start(1);
        QTRY_VERIFY(phone.last(9)[u"message"].toString().contains(u"could not be shown"_s));
        QVERIFY(!home.stage.busy());
    }

    /// Between a yes and the first picture there is a while in which nothing can be seen.
    void onItsWay()
    {
        Home home;
        Fsender phone(home.door.fcastPort());
        QVERIFY(!home.stage.loading());
        phone.film();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        QVERIFY(home.stage.loading());
        QCOMPARE(home.stage.whose(), u"Priya's phone"_s);
        QVERIFY(home.player.wasTold(u"\"osd-msg1\",\"$>Loading"_s));
        // Pressing OK once more must not have it start as a still picture.
        const char *ok = R"({"event":"client-message","args":["ok"]})";
        home.player.event(ok);
        QVERIFY(!home.player.wasTold(u"cycle"_s));
        home.player.told.clear();
        home.player.seen();
        QVERIFY(!home.stage.loading());
        QVERIFY(home.player.wasTold(u"\"osd-msg1\",\"\""_s));
        home.player.event(ok);
        QVERIFY(home.player.wasTold(u"[\"cycle\",\"pause\"]"_s));
        home.player.event(R"({"event":"property-change","name":"pause","data":true})");
        QCOMPARE(home.player.state(), Player::Paused);
        home.player.told.clear();
        home.player.event(ok);
        QVERIFY(home.player.wasTold(u"[\"cycle\",\"pause\"]"_s));
    }

    /// A song has only its name to show, which takes the place of "Loading…".
    void nameOfASong()
    {
        Pretend player;
        Item song;
        song.url = QUrl(u"http://192.0.2.7/a.flac"_s);
        song.mime = u"audio/flac"_s;
        song.title = u"Sea"_s;
        player.play(song);
        QVERIFY(player.wasTold(u"$>Loading"_s) && !player.wasTold(u"\"osd-msg1\",\"$>Sea"_s));
        player.told.clear();
        player.seen();
        const QString place = u"\"osd-msg1\",\"${time-pos}\\n"_s, time = u"\"osd-msg1\",\"${time-pos}${?duration: / ${duration}}\\n"_s; // Nothing else would move.
        QVERIFY(player.wasTold(place + u"$>Sea\""_s));
        // Its name may hold what mpv would work out, so nothing of ours comes after it.
        player.event(R"({"event":"property-change","name":"pause","data":true})");
        QVERIFY(player.wasTold(u"\"osd-msg1\",\"Paused  "_s) && player.told.filter(u"osd-msg1"_s).last().endsWith(u"\\n$>Sea\"]"_s));
        // Without a note right after them mpv may never draw them (Player::speak).
        QCOMPARE(player.told.last(), u"[\"show-text\",\"\",1]"_s);
        player.event(R"({"event":"property-change","name":"pause","data":false})");
        // What was sent stands below it. It is asked for with every song: mpv does not say it by itself
        // when two came the same way.
        const auto came = [&player](const char *codec, int rate, const char *format = "s16") {
            player.event(QStringLiteral(R"({"request_id":0,"error":"success","data":{"samplerate":%1,"format":"%2"}})").arg(rate).arg(QLatin1StringView(format)).toUtf8().constData());
            player.event(QStringLiteral(R"({"request_id":0,"error":"success","data":{"type":"audio","codec":"%1","demux-samplerate":%2,"demux-duration":200.5}})").arg(QLatin1StringView(codec)).arg(rate).toUtf8().constData());
        };
        const QString asks = u"[\"get_property\",\"audio-params\"][\"get_property\",\"current-tracks/audio\"]"_s, rate = QLocale().toString(44.1);
        for (int i = 0; i < 2; ++i) {
            player.play(song);
            player.told.clear();
            came("mp3", 48000); // Too late, about the one before.
            QVERIFY(!player.wasTold(u"osd-msg1"_s));
            player.seen();
            QVERIFY(player.told.join(QString()).contains(asks) && player.wasTold(place + u"$>Sea\""_s));
            came("flac", 44100);
            QVERIFY(player.told.last().endsWith(time + u"Up repeats a part.\\n$>Sea\\nSent as FLAC, %1 kHz, 16 bit\"]"_s.arg(rate)));
        }
        const auto says = [&player](const char *part) { return player.told.last().endsWith(u"$>Sea\\nSent as "_s + QLatin1StringView(part) + u"\"]"_s); };
        came("flac", 96000, "s32");
        QVERIFY(says("FLAC, 96 kHz, 24 bit"));
        came("alac", 48000, "s16p");
        QVERIFY(says("ALAC, 48 kHz, 16 bit"));
        came("pcm_s24le", 96000, "s32");
        QVERIFY(says("PCM, 96 kHz, 24 bit"));
        came("pcm_f32le", 96000, "float");
        QVERIFY(says("PCM, 96 kHz, 32 bit"));
        // What is packed with a loss has no such number, whatever mpv makes of it.
        came("mp3", 48000, "s16p");
        QVERIFY(says("MP3, 48 kHz"));
        // Nor may it say the number of the one before, should mpv not know this one's.
        came("flac", 96000, "s32");
        player.play(song);
        player.seen();
        const char *noLength = R"({"request_id":0,"error":"success","data":{"type":"audio","codec":"flac","demux-samplerate":96000}})";
        player.event(R"({"event":"property-change","name":"seekable","data":false})");
        player.event(noLength);
        QVERIFY(says("FLAC, 96 kHz"));
        // It said no length either, as with a radio station, where mpv would count up what it has loaded.
        QVERIFY(player.told.last().contains(place) && !player.told.last().contains(u"duration"_s));
        // A file that one can move in has one all the same.
        player.event(R"({"event":"property-change","name":"seekable","data":true})");
        player.event(noLength);
        QVERIFY(player.told.last().contains(time));
        player.event(R"({"event":"property-change","name":"seekable","data":false})");
        // The song before begins just as the next is sent: it is not the next that began.
        player.play(song);
        player.told.clear();
        player.event(R"({"event":"playback-restart"})");
        QVERIFY(player.told.isEmpty() && player.state() == Player::Loading);
        player.seen();
        QVERIFY(player.told.join(QString()).contains(asks));
        // A name that nobody knows, one that is not what it seems, and no rate.
        player.told.clear();
        for (const auto &[codec, rate] : {std::pair{"wmav2", 44100}, {"pcm_mulaw", 8000}, {"flac", 0}}) {
            player.told.clear();
            came(codec, rate);
            QVERIFY(!player.told.isEmpty() && player.told.last().endsWith(time + u"Up repeats a part.\\n$>Sea\"]"_s));
        }
        // A film shows its picture.
        song.mime = u"video/mp4"_s;
        player.play(song);
        player.seen();
        QVERIFY(!player.wasTold(u"get_property"_s));
    }

    /// The place in the film is gone with it, and the words would say "(unavailable)" for a moment.
    void wordsEndWithIt_data()
    {
        QTest::addColumn<QByteArray>("why");
        for (const char *why : {"stop", "eof", "error"})
            QTest::newRow(why) << QByteArray(why);
    }
    void wordsEndWithIt()
    {
        QFETCH(const QByteArray, why);
        Pretend player;
        Item item;
        item.url = QUrl(u"http://192.0.2.7/a.mp4"_s);
        player.play(item);
        player.seen();
        player.event(R"({"event":"property-change","name":"pause","data":true})");
        player.told.clear();
        if (why == "stop")
            player.stop();
        else
            player.event(QByteArray(R"({"event":"end-file","reason":")" + why + R"("})"));
        QCOMPARE(player.state(), Player::Idle);
        QCOMPARE(player.told.last(), u"[\"set_property\",\"osd-msg1\",\"\"]"_s);
    }

    /// A computer's screen comes in with mpv itself, and nothing is loaded later.
    void screenBegins()
    {
        Pretend player;
        Item screen;
        screen.url = QUrl(u"http://192.0.2.7/whep"_s);
        screen.mime = u"application/x-whep"_s;
        QVERIFY(rules::isScreen(screen));
        player.play(screen);
        player.event(R"({"event":"playback-restart"})");
        QCOMPARE(player.state(), Player::Playing);
    }

    /// The remote's keys go to mpv, and what they say there has to be what the player listens for.
    void keysOfTheRemote()
    {
        QFile file(QStringLiteral(HERE "/session/keys.conf"));
        QVERIFY(file.open(QFile::ReadOnly));
        QHash<QByteArray, QByteArray> keys;
        for (const QByteArray &line : file.readAll().split('\n'))
            if (!line.startsWith('#') && line.contains(' '))
                keys.insert(line.left(line.indexOf(' ')), line.mid(line.indexOf(' ') + 1));
        for (const char *key : {"ENTER", "KP_ENTER", "SPACE", "PLAYPAUSE"})
            QCOMPARE(keys.value(key), QByteArray("script-message ") + Player::okWord);
        for (const auto &[key, word] : {std::pair{"LEFT", Player::backWord}, {"RIGHT", Player::onWord}, {"REWIND", Player::farBackWord}, {"FORWARD", Player::farOnWord}})
            QCOMPARE(keys.value(key), QByteArray("repeatable script-message ") + word); // Held down, it moves on.
        QCOMPARE(keys.value("UP"), QByteArray("script-message ") + Player::repeatWord);
        for (const char *key : {"ESC", "BS", "GO_BACK", "STOP", "CLOSE_WIN"})
            QCOMPARE(keys.value(key), "quit " + QByteArray::number(Player::endedByHand));
        // Otherwise a press of a third of a second counts twice.
        QVERIFY(Player::command({}, u"keys"_s, u"screen"_s).contains(u"--input-ar-delay=500"_s));
    }

    /// What the arrows do is said at once, before the picture follows.
    void movesTenSeconds()
    {
        Pretend player;
        Item item;
        item.url = QUrl(u"http://192.0.2.7/a.mp4"_s);
        player.play(item);
        const auto press = [&player](const char *word) { player.press(word); };
        const auto says = [&player](const char *name, double value) {
            player.event(QByteArray("{\"event\":\"property-change\",\"name\":\"") + name + "\",\"data\":" + QByteArray::number(value) + '}');
        };
        press(Player::backWord);
        QVERIFY(player.told.isEmpty()); // Nothing is there yet.
        player.seen();
        says("duration", 60);
        says("time-pos", 30);
        press(Player::backWord);
        QCOMPARE(player.told.size(), 2);
        QVERIFY(player.told[0].contains(u"[\"show-text\",\"10 seconds back\\nUp repeats a part.\""_s));
        QVERIFY(player.told[1].contains(u"\"seek\",20,\"absolute+exact\"]"_s));
        press(Player::onWord);
        QVERIFY(player.told[0].contains(u"\"10 seconds on\""_s));
        QVERIFY(player.told[1].contains(u"\"seek\",30,\"absolute+exact\"]"_s));
        // Held down it comes again and again, but not faster than a slow device can follow.
        press(Player::onWord);
        QVERIFY(player.told.isEmpty());
        QTest::qWait(200);
        press(Player::onWord);
        // The second goes on from the first, also where the picture has not followed yet.
        QVERIFY(player.wasTold(u"\"seek\",40,"_s));
        // Never over the end, which would close the film.
        says("time-pos", 55);
        QTest::qWait(1100);
        press(Player::onWord);
        QVERIFY(player.wasTold(u"\"seek\",57,"_s));
        says("time-pos", 59);
        QTest::qWait(1100);
        press(Player::onWord);
        QVERIFY(player.wasTold(u"\"seek\",59,"_s));
        press(Player::farBackWord);
        QVERIFY(player.wasTold(u"\"seek\",29,"_s) && player.wasTold(u"30 seconds back"_s));
        press(Player::farOnWord);
        QVERIFY(player.wasTold(u"\"seek\",57,"_s) && player.wasTold(u"30 seconds on"_s));
        // The sender moved it in between: the next press counts from there.
        player.seek(20);
        says("time-pos", 20);
        press(Player::onWord);
        QVERIFY(player.wasTold(u"\"seek\",30,"_s));
        says("time-pos", 4);
        QTest::qWait(1100);
        press(Player::backWord);
        QVERIFY(player.wasTold(u"\"seek\",0,"_s));
        press("something");
        QVERIFY(player.told.isEmpty());
        // Pausing says what the arrows are for. Going on doesn't.
        press(Player::okWord);
        QVERIFY(player.wasTold(u"cycle"_s) && player.wasTold(u"\"osd-bar\",\"show-progress\""_s));
        player.event(R"({"event":"property-change","name":"pause","data":true})");
        // It stays as long as the film stands still.
        QVERIFY(player.wasTold(u"\"osd-msg1\",\"Paused  ${time-pos}"_s) && player.wasTold(u"Up repeats a part"_s));
        press(Player::okWord);
        QVERIFY(player.wasTold(u"cycle"_s));
        player.event(R"({"event":"property-change","name":"pause","data":false})");
        QVERIFY(player.wasTold(u"\"osd-msg1\",\"\""_s) && !player.wasTold(u"Up repeats a part"_s));
    }

    /// The player's window is over the page at once, and black until it can write. So it knows its first words
    /// from the start, and which fonts there are.
    void noBlackWindow()
    {
        const QStringList line = Player::command({}, u"keys"_s, u"screen"_s);
        QVERIFY(line.contains(u"--osd-msg1=$>Loading…"_s));
        const auto at = line.indexOf(u"/tmp/.cache/fontconfig"_s);
        QVERIFY(at > line.indexOf(u"--tmpfs"_s) && at < line.indexOf(u"--"_s));
        QCOMPARE(line[at - 2], u"--ro-bind-try"_s);
        // Not the system's, which is empty on the TV.
        QCOMPARE(line[at - 1], QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/fontconfig"_s);
        QVERIFY(line.contains(u"--osd-border-style=background-box"_s)); // Words over a bright film can be read.
        // Opened only with the film, it would come over whatever someone went on to.
        QVERIFY(line.contains(u"--force-window=immediate"_s));
    }

    /// The words follow the size chosen for the home screen, which may hold anything.
    void sizeOfTheHomeScreen()
    {
        QTemporaryDir folder;
        const auto before = qgetenv("XDG_CONFIG_HOME");
        const auto back = qScopeGuard([&before] { before.isEmpty() ? qunsetenv("XDG_CONFIG_HOME") : qputenv("XDG_CONFIG_HOME", before); });
        qputenv("XDG_CONFIG_HOME", folder.path().toUtf8());
        const auto black = [] { return Player::command({}, u"keys"_s, u"screen"_s).contains(u"--osd-back-color=#FF000000"_s); };
        const auto large = [](const char *size) { return Player::command({}, u"keys"_s, u"screen"_s).contains(u"--osd-font-size="_s + QLatin1StringView(size)); };
        QVERIFY(large("30") && !black());
        QVERIFY(QDir(folder.path()).mkdir(u"crumpet-home"_s));
        for (const auto &[chosen, shown] : {std::pair{"1.25", "38"}, {"1.6", "48"}, {"9", "48"}, {"0.1", "24"}}) {
            QFile file(folder.filePath(u"crumpet-home/settings.conf"_s));
            QVERIFY(file.open(QFile::WriteOnly));
            file.write(QByteArray("[General]\nsize=") + chosen + '\n');
            file.close();
            QVERIFY2(large(shown) && !black(), chosen);
        }
        // So does the contrast, also when a computer shows its screen.
        QFile file(folder.filePath(u"crumpet-home/settings.conf"_s));
        QVERIFY(file.open(QFile::WriteOnly));
        file.write("[General]\ncontrast=true\n");
        file.close();
        QVERIFY(black());
        Item screen;
        screen.url = QUrl(u"http://192.0.2.7/whep"_s);
        screen.mime = u"application/x-whep"_s;
        QVERIFY(rules::isScreen(screen) && Player::command(screen, u"keys"_s, u"screen"_s).contains(u"--osd-back-color=#FF000000"_s));
    }

    /// A song has no picture that words would be in the way of, so what Up does and did stands there all the time.
    void saysThePartOfASong()
    {
        Pretend player;
        Item song;
        song.url = QUrl(u"http://192.0.2.7/a.m4a"_s);
        song.mime = u"audio/mp4"_s;
        song.title = u"Alto"_s;
        player.play(song);
        player.seen();
        player.event(R"({"request_id":0,"error":"success","data":{"type":"audio","codec":"aac","demux-samplerate":44100,"demux-duration":200.5}})");
        const auto stands = [&player](const QString &part) {
            const QStringList words = player.told.filter(u"osd-msg1"_s);
            // Not twice, and not only for a while.
            return !words.isEmpty() && words.last().contains(u"${duration}}\\n"_s + part) && words.last().contains(u"\\n$>Alto"_s) && !player.told.filter(u"show-text"_s).join(QString()).contains(part);
        };
        const auto up = [&player](int second) {
            player.event(QByteArray("{\"event\":\"property-change\",\"name\":\"time-pos\",\"data\":" + QByteArray::number(second) + '}'));
            player.told.clear();
            player.press(Player::repeatWord);
        };
        QVERIFY(stands(u"Up repeats a part."_s));
        player.told.clear();
        player.press(Player::backWord);
        QVERIFY(player.wasTold(u"10 seconds back"_s) && !player.wasTold(u"Up repeats"_s));
        up(12);
        QVERIFY(stands(u"The part to repeat begins here."_s));
        up(20);
        QVERIFY(stands(u"This part is repeated now. Up ends that."_s));
        up(15);
        QVERIFY(stands(u"Up repeats a part."_s) && player.told.last().contains(u"any more"_s));
        // The next one is not repeated.
        up(12);
        player.told.clear();
        player.play(song);
        QVERIFY(player.told.filter(u"osd-msg1"_s).last().contains(u"Loading"_s));
    }

    /// Most look for the part with the film standing still, and a note would be gone before they go on.
    void saysThePartWhilePaused()
    {
        Pretend player;
        Item item;
        item.url = QUrl(u"http://192.0.2.7/a.mp4"_s);
        player.play(item);
        player.seen();
        const auto at = [&player](int second) { player.event(QByteArray("{\"event\":\"property-change\",\"name\":\"time-pos\",\"data\":" + QByteArray::number(second) + '}')); };
        const auto pause = [&player](bool now) {
            player.told.clear();
            player.event(now ? R"({"event":"property-change","name":"pause","data":true})" : R"({"event":"property-change","name":"pause","data":false})");
        };
        const auto stands = [&player](const QString &part) {
            const QStringList words = player.told.filter(u"osd-msg1"_s);
            return !words.isEmpty() && words.last().contains(u"Paused"_s) && words.last().contains(part) && player.told.filter(u"show-text"_s).join(QString()).remove(u"[\"show-text\",\"\",1]"_s).isEmpty();
        };
        at(12);
        pause(true);
        QVERIFY(stands(u"Up repeats a part."_s));
        player.press(Player::repeatWord);
        QVERIFY(stands(u"begins here"_s) && !player.wasTold(u"Up repeats a part."_s));
        at(20);
        player.press(Player::repeatWord);
        QVERIFY(stands(u"is repeated now"_s));
        // Once more for whoever looked away, and then the film is free of it.
        pause(false);
        QVERIFY(player.wasTold(u"\"osd-msg1\",\"\""_s) && player.told.last().contains(u"\"show-text\",\"This part is repeated now"_s));
        pause(true);
        QVERIFY(stands(u"is repeated now"_s));
        player.press(Player::repeatWord);
        QVERIFY(player.told.filter(u"osd-msg1"_s).last().contains(u"Up repeats a part."_s) && player.told.last().contains(u"any more"_s));
        // The next press takes back what the one before said.
        player.press(Player::repeatWord);
        QVERIFY(stands(u"begins here"_s) && player.told.last() == u"[\"show-text\",\"\",1]"_s);
        player.press(Player::repeatWord);
        QVERIFY(player.told.last().contains(u"too short"_s));
        pause(false);
        QVERIFY(!player.wasTold(u"show-text"_s));
        // The next film comes while this one is paused, and may take long.
        pause(true);
        player.press(Player::repeatWord);
        player.told.clear();
        player.play(item);
        QVERIFY(player.told.filter(u"osd-msg1"_s).last().contains(u"Loading"_s));
        pause(false);
        QVERIFY(!player.wasTold(u"osd-msg1"_s));
        // Or while it plays, and what is said about a part in it is still there.
        player.seen();
        at(12);
        player.press(Player::repeatWord);
        QVERIFY(player.told.last().contains(u"begins here"_s));
        player.told.clear();
        player.play(item);
        QVERIFY(player.wasTold(u"[\"show-text\",\"\",1]"_s));
    }

    void repeatsAPart()
    {
        Pretend player;
        Item item;
        item.url = QUrl(u"http://192.0.2.7/a.mp4"_s);
        player.play(item);
        player.seen();
        const auto up = [&player](double at) {
            player.event(QByteArray("{\"event\":\"property-change\",\"name\":\"time-pos\",\"data\":" + QByteArray::number(at) + '}'));
            player.press(Player::repeatWord);
        };
        const auto plays = [&player](double at) { player.event(QByteArray("{\"event\":\"property-change\",\"name\":\"time-pos\",\"data\":" + QByteArray::number(at) + '}')); };
        up(12);
        QVERIFY(player.wasTold(u"\"ab-loop-a\",12]"_s) && player.wasTold(u"begins here"_s));
        up(20);
        QVERIFY(player.wasTold(u"\"ab-loop-b\",20]"_s) && player.wasTold(u"is repeated now"_s));
        // An arrow right before it does not count any more.
        up(20);
        up(12);
        player.press(Player::onWord);
        up(20);
        plays(12);
        player.press(Player::backWord);
        QVERIFY(player.wasTold(u"\"seek\",2,"_s));
        QVERIFY(player.wasTold(u"10 seconds back"_s) && !player.wasTold(u"Up repeats"_s)); // They know by now.
        up(12);
        up(12);
        up(20);
        // By then mpv is past the end, and would never turn back by itself.
        QVERIFY(player.wasTold(u"\"seek\",12,\"absolute+exact\"]"_s));
        up(15);
        QVERIFY(player.wasTold(u"\"ab-loop-a\",\"no\"]"_s) && player.wasTold(u"\"ab-loop-b\",\"no\"]"_s) && player.wasTold(u"any more"_s));
        // Someone who went back before the beginning, or pressed twice, has chosen no part.
        up(30);
        up(30.5);
        QVERIFY(player.wasTold(u"\"ab-loop-a\",\"no\"]"_s) && player.wasTold(u"too short"_s));
        // Whoever moves on past the part has left it, and the next press begins a new one.
        up(40);
        up(50);
        player.told.clear();
        plays(52.5); // Said before mpv turned back.
        QVERIFY(player.told.isEmpty());
        plays(50.4);
        plays(40);
        plays(50.4);
        plays(35);
        QVERIFY(player.told.isEmpty());
        plays(60);
        QVERIFY(player.wasTold(u"\"ab-loop-b\",\"no\"]"_s) && player.wasTold(u"any more"_s));
        up(61);
        QVERIFY(player.wasTold(u"\"ab-loop-a\",61]"_s));
        up(61);
        // Nor has whoever sends the next film.
        up(12);
        player.told.clear();
        player.play(item);
        QVERIFY(player.wasTold(u"\"ab-loop-a\",\"no\"]"_s) && player.wasTold(u"\"ab-loop-b\",\"no\"]"_s));
        player.seen();
        up(5);
        QVERIFY(player.wasTold(u"\"ab-loop-a\",5]"_s));
    }

    /// Neither has a length to move in.
    void nothingToMoveIn()
    {
        for (const auto &[mime, url] : {std::pair{u"image/png"_s, u"http://192.0.2.7/a.png"_s}, {u"application/x-whep"_s, u"http://192.0.2.7:9/whep"_s}}) {
            Pretend player;
            Item item;
            item.url = QUrl(url);
            item.mime = mime;
            player.play(item);
            player.seen();
            for (const char *word : {Player::backWord, Player::onWord, Player::repeatWord}) {
                player.press(word);
                QVERIFY(player.told.isEmpty());
            }
            player.event(R"({"event":"property-change","name":"pause","data":true})");
            const auto paused = u"\"osd-msg1\",\"Paused\""_s;
            QCOMPARE(player.wasTold(paused), mime != "image/png"_L1);
            // One of a list would have made room for the next.
            item.showFor = 5;
            player.play(item);
            player.seen();
            player.told.clear();
            player.event(R"({"event":"property-change","name":"pause","data":true})");
            QVERIFY(player.wasTold(paused));
        }
    }

    /// A simple sender can only send a film from start to end. mpv moves in what it has loaded, may
    /// refuse the rest, and must not be told to repeat what may be gone.
    void onlyFromStartToEnd()
    {
        Pretend player;
        Item item;
        item.url = QUrl(u"http://192.0.2.7/a.mp4"_s);
        player.play(item);
        player.event(R"({"event":"property-change","name":"seekable","data":false})");
        player.seen();
        player.event(R"({"event":"property-change","name":"time-pos","data":30})");
        player.press(Player::onWord);
        QVERIFY(player.wasTold(u"\"seek\",40,"_s));
        QVERIFY(player.told.last().contains(u"show-progress"_s) && !player.wasTold(u"10 seconds"_s));
        player.press(Player::backWord);
        QVERIFY(player.wasTold(u"\"seek\",20,"_s)); // Not 30: nobody knows whether it got to 40.
        // A part is repeated only if mpv has it still, with something to spare.
        const auto part = [&player](const char *kept) {
            player.event(R"({"event":"property-change","name":"time-pos","data":30})");
            player.press(Player::repeatWord);
            QVERIFY(player.wasTold(u"\"ab-loop-a\",30]"_s));
            player.event(R"({"event":"property-change","name":"time-pos","data":40})");
            player.press(Player::repeatWord);
            QVERIFY(player.wasTold(u"demuxer-cache-state"_s) && !player.wasTold(u"ab-loop"_s));
            player.told.clear();
            player.event(QByteArray(R"({"request_id":0,"error":"success","data":{)") + kept + "}}");
        };
        // The part and 10 seconds before it are 20 seconds. Of 60 MB in 40 seconds that is 30 MB.
        for (const char *good : {R"("total-bytes":90000000,"fw-bytes":50000000,"seekable-ranges":[{"start":3,"end":9},{"start":29,"end":60}])", R"("total-bytes":110000000,"fw-bytes":50000000,"seekable-ranges":[{"start":0,"end":60}])",
                 R"("total-bytes":9,"fw-bytes":1,"seekable-ranges":[{"start":20,"end":36}])"}) {
            part(good);
            QVERIFY(player.wasTold(u"\"ab-loop-b\",40]"_s) && player.wasTold(u"\"seek\",30,"_s) && player.wasTold(u"is repeated now"_s));
            player.press(Player::repeatWord);
            QVERIFY(player.wasTold(u"any more"_s));
        }
        for (const char *bad : {R"("total-bytes":100000000,"fw-bytes":50000000,"seekable-ranges":[{"start":29,"end":60}])", R"("total-bytes":9,"fw-bytes":1,"seekable-ranges":[{"start":31,"end":60}])",
                 R"("total-bytes":9,"fw-bytes":1,"seekable-ranges":[{"start":0,"end":29}])", R"("seekable-ranges":[])"}) {
            part(bad);
            QVERIFY(player.wasTold(u"too long"_s) && player.wasTold(u"\"ab-loop-a\",\"no\""_s) && !player.wasTold(u"seek\",30"_s));
        }
        // An answer that comes after the next film has begun is about nothing any more.
        player.event(R"({"event":"property-change","name":"time-pos","data":30})");
        player.press(Player::repeatWord);
        player.event(R"({"event":"property-change","name":"time-pos","data":40})");
        player.press(Player::repeatWord);
        player.play(item);
        player.told.clear();
        player.event(R"({"request_id":0,"error":"success","data":{"seekable-ranges":[{"start":0,"end":60}]}})");
        QVERIFY(player.told.isEmpty());
    }

    /// A film that a phone in the house sent has nothing to do with paid films.
    void whyNot_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<bool>("paid");
        QTest::newRow("from the phone") << u"http://192.168.1.7:8080/choir.mp4"_s << false;
        QTest::newRow("by its name") << u"http://Pixel.local/choir.mp4"_s << false;
        QTest::newRow("from the web") << u"https://films.example/a.mpd"_s << true;
    }
    void whyNot()
    {
        QFETCH(QString, url);
        QFETCH(bool, paid);
        Home home;
        Fsender phone(home.door.fcastPort());
        phone.film(url);
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        QVERIFY(home.stage.busy());
        home.player.ended(1);
        const QString why = home.stage.property("trouble").toString();
        QVERIFY(why.startsWith(u"This could not be shown."_s));
        QCOMPARE(why.contains(u"paid films"_s), paid);
    }

    /// How the program ends says whether someone at the TV ended it.
    void endOfTheProgram_data()
    {
        QTest::addColumn<int>("code");
        QTest::addColumn<bool>("failure");
        QTest::newRow("back") << Player::endedByHand << false;
        QTest::newRow("by itself") << 0 << true;
        QTest::newRow("mpv could not") << 2 << true;
    }
    void endOfTheProgram()
    {
        QFETCH(int, code);
        QFETCH(bool, failure);
        Pretend player;
        player.play({});
        QSignalSpy failed(&player, &Player::failed), closed(&player, &Player::closed);
        player.ended(code);
        QCOMPARE(failed.size(), failure ? 1 : 0);
        QCOMPARE(closed.size(), failure ? 0 : 1);
    }

    /// Back while it loads is nothing to complain about on the page.
    void backWhileLoading()
    {
        for (const bool byHand : {true, false}) {
            Home home;
            Fsender phone(home.door.fcastPort());
            phone.film();
            QTRY_VERIFY(!home.guests.asking().isEmpty());
            home.guests.answer(true);
            QSignalSpy failed(&home.stage, &Stage::failed);
            home.player.ended(byHand ? Player::endedByHand : 1);
            QCOMPARE(failed.size(), byHand ? 0 : 1);
            QCOMPARE(home.stage.property("trouble").toString().isEmpty(), byHand);
            QVERIFY(!home.stage.busy());
        }
    }

    void pausedEarly()
    {
        Pretend player;
        Item item;
        item.url = QUrl(u"http://192.0.2.7/a.mp4"_s);
        player.play(item);
        player.event(R"({"event":"property-change","name":"pause","data":true})");
        player.seen();
        QCOMPARE(player.state(), Player::Paused);
    }

    void notFromHere()
    {
        Home home;
        Fsender phone(home.door.fcastPort());
        for (const auto *url : {"http://127.0.0.1:631/", "file:///etc/passwd"}) {
            phone.heard.clear();
            phone.film(QString::fromLatin1(url));
            QTRY_VERIFY(phone.last(9)[u"message"].toString().contains(u"cannot fetch"_s));
        }
        // The live screen of somebody else's computer.
        phone.heard.clear();
        phone.say(1, {{u"container"_s, u"application/x-whep"_s}, {u"url"_s, u"http://192.0.2.9:9000/x"_s}});
        QTRY_VERIFY(phone.last(9)[u"message"].toString().contains(u"cannot fetch"_s));
        QVERIFY(home.guests.asking().isEmpty());
        // What a web page would send.
        QTcpSocket page;
        page.connectToHost(QHostAddress::LocalHost, home.door.fcastPort());
        page.write("POST / HTTP/1.1\r\nHost: x\r\n\r\n");
        QTRY_COMPARE(page.state(), QAbstractSocket::UnconnectedState);
    }

    void lists()
    {
        Home home;
        Fsender phone(home.door.fcastPort());
        QJsonArray items;
        for (const auto *name : {"one", "two", "three"})
            items << QJsonObject{{u"container"_s, u"image/png"_s}, {u"url"_s, u"http://192.0.2.7/"_s + QLatin1StringView(name)}, {u"showDuration"_s, 1}};
        phone.say(1, {{u"container"_s, u"application/json"_s}, {u"content"_s, QString::fromUtf8(QJsonDocument(QJsonObject{{u"contentType"_s, 0}, {u"items"_s, items}}).toJson())}});
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        home.player.seen();
        QTRY_COMPARE(home.stage.at(), 1); // By itself after its second.
        phone.say(16, {{u"itemIndex"_s, 2}});
        QTRY_COMPARE(home.stage.at(), 2);
        phone.say(16, {{u"itemIndex"_s, 3}});
        phone.say(4);
        QTRY_VERIFY(!home.stage.busy());
        QVERIFY(home.stage.items().isEmpty());
    }

    void couldNotBeShown()
    {
        Home home;
        Fsender phone(home.door.fcastPort());
        phone.film();
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(true);
        // The end of what was there before says nothing about this one.
        home.player.event(R"({"event":"end-file","reason":"error"})");
        QVERIFY(home.stage.busy());
        home.player.event(R"({"event":"start-file"})");
        home.player.event(R"({"event":"end-file","reason":"error"})");
        QTRY_VERIFY(phone.last(9)[u"message"].toString().contains(u"could not be shown"_s));
        QVERIFY(!home.stage.busy());
        QVERIFY(!home.stage.property("trouble").toString().isEmpty());
    }

    void dlna()
    {
        Home home;
        const quint16 port = home.door.dlnaPort();
        QVERIFY(web(port, "GET /device.xml\n").contains("<friendlyName>Den</friendlyName>"));
        for (const auto *service : {"AVTransport", "RenderingControl", "ConnectionManager"})
            QVERIFY(web(port, "GET /about/" + QByteArray(service) + "\n").contains("<scpd"));
        QVERIFY(ask(port, "ConnectionManager", "GetProtocolInfo").contains("video/mp4"));
        QCOMPARE(stateOf(port), "NO_MEDIA_PRESENT");
        QVERIFY(choose(port).startsWith("HTTP/1.1 200"));
        QCOMPARE(stateOf(port), "STOPPED");
        QVERIFY(play(port).startsWith("HTTP/1.1 200"));
        QCOMPARE(stateOf(port), "TRANSITIONING");
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        QVERIFY(ask(port, "RenderingControl", "SetVolume", "<Channel>Master</Channel><DesiredVolume>10</DesiredVolume>").startsWith("HTTP/1.1 200"));
        QCOMPARE(home.player.volume(), 1.0);
        QCOMPARE(home.player.started, 0);
        home.guests.answer(true);
        home.player.seen();
        QCOMPARE(stateOf(port), "PLAYING");
        home.player.event(R"({"event":"property-change","name":"duration","data":3723})");
        home.player.event(R"({"event":"property-change","name":"time-pos","data":61.5})");
        const QByteArray where = ask(port, "AVTransport", "GetPositionInfo");
        QVERIFY(where.contains("<TrackDuration>1:02:03<") && where.contains("<RelTime>0:01:01<"));
        QVERIFY(ask(port, "AVTransport", "Seek", "<Unit>REL_TIME</Unit><Target>0:10:00</Target>").startsWith("HTTP/1.1 200"));
        QVERIFY(home.player.wasTold(u"[\"seek\",600"_s));
        QVERIFY(ask(port, "AVTransport", "Seek", "<Unit>TRACK_NR</Unit><Target>1</Target>").contains("<errorCode>710"));
        QVERIFY(ask(port, "RenderingControl", "SetVolume", "<Channel>Master</Channel><DesiredVolume>10</DesiredVolume>").startsWith("HTTP/1.1 200"));
        QCOMPARE(home.player.volume(), 0.1);
        QVERIFY(ask(port, "RenderingControl", "SetVolume", "<Channel>Master</Channel><DesiredVolume>101</DesiredVolume>").contains("<errorCode>601"));
        // One song after the other.
        QVERIFY(ask(port, "AVTransport", "SetNextAVTransportURI", "<NextURI>http://192.0.2.7/next.mp3</NextURI><NextURIMetaData></NextURIMetaData>").startsWith("HTTP/1.1 200"));
        home.player.event(R"({"event":"end-file","reason":"eof"})");
        QTRY_VERIFY(home.player.wasTold(u"next.mp3"_s));
        home.player.seen();
        QVERIFY(ask(port, "AVTransport", "Stop").startsWith("HTTP/1.1 200"));
        QCOMPARE(stateOf(port), "STOPPED");
    }

    void dlnaRefused()
    {
        Home home;
        const quint16 port = home.door.dlnaPort();
        QVERIFY(choose(port, "http://127.0.0.1/x").contains("<errorCode>716"));
        choose(port);
        play(port);
        QTRY_VERIFY(!home.guests.asking().isEmpty());
        home.guests.answer(false);
        QCOMPARE(stateOf(port), "STOPPED");
        QVERIFY(ask(port, "AVTransport", "GetTransportInfo").contains("ERROR_OCCURRED"));
        QCOMPARE(home.player.started, 0);
    }

    /// What one person shows, another who was not let in neither sees nor steers.
    void dlnaStranger()
    {
        Home home;
        const quint16 port = home.door.dlnaPort();
        Item item;
        item.url = QUrl(u"http://192.0.2.7/a.mp4"_s);
        item.mime = u"video/mp4"_s;
        home.stage.show({QHostAddress(u"192.0.2.9"_s), u"Another"_s}, {item}, 0, [](const QString &) {});
        home.guests.answer(true);
        home.player.seen();
        QVERIFY(home.stage.busy());
        // Free, as far as this one can tell.
        QCOMPARE(stateOf(port), "STOPPED");
        ask(port, "RenderingControl", "SetVolume", "<Channel>Master</Channel><DesiredVolume>10</DesiredVolume>");
        ask(port, "RenderingControl", "SetMute", "<Channel>Master</Channel><DesiredMute>1</DesiredMute>");
        QCOMPARE(home.player.volume(), 1.0);
        QVERIFY(!home.player.muted());
        QVERIFY(ask(port, "AVTransport", "Pause").contains("<errorCode>701"));
        ask(port, "AVTransport", "Stop");
        QVERIFY(home.stage.busy());
        // FCast tells it nothing either.
        Fsender phone(home.door.fcastPort());
        phone.say(12);
        QTRY_VERIFY(std::any_of(phone.heard.begin(), phone.heard.end(), [](const auto &one) { return one.first == 13; }));
        QTest::qWait(1200); // It would be told each second.
        QVERIFY(phone.last(6).isEmpty());
    }

    void dlnaChangesMind()
    {
        Home home;
        const quint16 port = home.door.dlnaPort();
        choose(port);
        play(port);
        play(port); // Pressed twice.
        QCOMPARE(stateOf(port), "TRANSITIONING");
        QVERIFY(!ask(port, "AVTransport", "GetTransportInfo").contains("ERROR_OCCURRED"));
        QVERIFY(!home.guests.asking().isEmpty());
        // A yes to a question about the first must not show the first after all. The question stays, as one
        // that comes and goes could not be answered.
        QSignalSpy asked(&home.guests, &Guests::asks);
        choose(port, "http://192.0.2.7/b.mp4");
        QCOMPARE(stateOf(port), "STOPPED");
        for (int i = 0; i < 5; ++i) {
            choose(port, "http://192.0.2.7/b.mp4");
            play(port);
        }
        QCOMPARE(asked.size(), 0);
        QVERIFY(!home.guests.asking().isEmpty());
        QVERIFY(!home.guests.findChild<QTimer *>(u"fades"_s)->isActive());
        home.guests.answer(true);
        QVERIFY(home.player.wasTold(u"b.mp4"_s) && !home.player.wasTold(u"a.mp4"_s));
        home.guests.forget();
        play(port);
        QVERIFY(!home.guests.asking().isEmpty());
        ask(port, "AVTransport", "Stop");
        QCOMPARE(stateOf(port), "STOPPED");
        // After Stop the question goes by itself.
        auto *fades = home.guests.findChild<QTimer *>(u"fades"_s);
        QVERIFY(fades->isActive());
        fades->start(1);
        QTRY_VERIFY(home.guests.asking().isEmpty());
        fades->setInterval(10000);
        play(port);
        ask(port, "AVTransport", "Stop");
        // Until then a yes shows nothing.
        const int before = home.player.told.filter(u"loadfile"_s).size();
        home.guests.answer(true);
        QVERIFY(!home.stage.busy());
        QCOMPARE(home.player.told.filter(u"loadfile"_s).size(), before);
        // Also when someone who was let in chose something in the meantime.
        Home both;
        Dlna dlna(&both.stage, u"Den"_s, u"12345678-bbbb"_s);
        const auto act = [&](const QByteArray &from, const QByteArray &name, const QByteArray &with = {}) {
            return dlna.answer({"POST", "/control/AVTransport", {{"soapaction", "x"}},
                                "<s:Envelope xmlns:s=\"e\"><s:Body><u:" + name + " xmlns:u=\"urn:schemas-upnp-org:service:AVTransport:1\"><InstanceID>0</InstanceID>" + with + "</u:" + name + "></s:Body></s:Envelope>"},
                               QHostAddress(QString::fromLatin1(from)));
        };
        const QByteArray song = "<CurrentURI>http://192.0.2.7/song.mp3</CurrentURI><CurrentURIMetaData></CurrentURIMetaData>";
        both.guests.ask({QHostAddress(u"192.0.2.10"_s), u"Let in"_s}, [](const QString &) {});
        both.guests.answer(true);
        act("192.0.2.9", "SetAVTransportURI", song);
        act("192.0.2.9", "Play", "<Speed>1</Speed>");
        QCOMPARE(both.guests.askingFrom(), u"192.0.2.9"_s);
        act("192.0.2.10", "SetAVTransportURI", song);
        act("192.0.2.9", "Stop");
        both.guests.answer(true);
        QVERIFY(!both.stage.busy());
        // Nor does a question come up that was stopped before anyone knew whether a child is there.
        Home slow(true);
        choose(slow.door.dlnaPort());
        slow.guests.ask({QHostAddress(QHostAddress::LocalHost), u"Phone"_s}, [](const QString &) {});
        slow.guests.withdraw(QHostAddress(QHostAddress::LocalHost));
        QTest::qWait(300);
        QVERIFY(slow.guests.asking().isEmpty());
    }

    void dlnaStrangeRequests()
    {
        Home home;
        const quint16 port = home.door.dlnaPort();
        // A page from the internet that calls this TV by a name of its own.
        QVERIFY(web(port, "GET /device.xml\n", {}, "evil.example:" + QByteArray::number(port)).startsWith("HTTP/1.1 400"));
        QVERIFY(web(port, "POST /control/AVTransport\n", "x").startsWith("HTTP/1.1 400"));
        QVERIFY(web(port, "GET /../../etc/passwd\n").startsWith("HTTP/1.1 404"));
        QVERIFY(web(port, "POST /control/AVTransport\nSOAPACTION: x\n", "<not xml").contains("<errorCode>401"));
        QVERIFY(ask(port, "AVTransport", "Play").contains("<errorCode>402"));
        QVERIFY(web(port, "PUT /device.xml\n").startsWith("HTTP/1.1 405"));
    }

    void dlnaNews()
    {
        Home home;
        const quint16 port = home.door.dlnaPort();
        // Nobody else may be sent anything (CVE-2020-12695).
        QVERIFY(web(port, "SUBSCRIBE /events/AVTransport\nCALLBACK: <http://192.0.2.1:80/>\nNT: upnp:event\n").startsWith("HTTP/1.1 412"));
        QTcpServer sender;
        QVERIFY(sender.listen(QHostAddress::LocalHost));
        QList<QByteArray> got;
        connect(&sender, &QTcpServer::newConnection, &sender, [&] {
            QTcpSocket *socket = sender.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [&got, socket] {
                socket->setProperty("all", socket->property("all").toByteArray() + socket->readAll());
                if (const QByteArray all = socket->property("all").toByteArray(); all.contains("</e:propertyset>")) {
                    got << all;
                    socket->write("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n");
                }
            });
        });
        const QByteArray said = web(port, "SUBSCRIBE /events/AVTransport\nCALLBACK: <http://127.0.0.1:" + QByteArray::number(sender.serverPort()) + "/x?y=1>\nNT: upnp:event\n");
        QVERIFY(said.contains("SID: uuid:"));
        QTRY_COMPARE(got.size(), 1);
        QVERIFY(got[0].startsWith("NOTIFY /x?y=1 ") && got[0].contains("SEQ: 0\r\n") && got[0].contains("NO_MEDIA_PRESENT"));
        choose(port);
        play(port);
        QTRY_VERIFY(got.last().contains("TRANSITIONING"));
        home.guests.answer(true);
        home.player.seen();
        QTRY_VERIFY(got.last().contains("PLAYING"));
        home.guests.forget();
        QTRY_VERIFY(got.last().contains("STOPPED"));

        // What another shows is no news for this one. Asked directly, as if from two addresses.
        Dlna dlna(&home.stage, u"Den"_s, u"12345678-bbbb"_s);
        const QHostAddress other(u"192.0.2.9"_s);
        QVERIFY(dlna.answer({"SUBSCRIBE", "/events/AVTransport", {{"callback", "<http://127.0.0.1:" + QByteArray::number(sender.serverPort()) + "/other>"}, {"nt", "upnp:event"}}, {}},
                            QHostAddress(QHostAddress::LocalHost)).contains("SID: uuid:"));
        const auto told = [&got] { return got | std::views::filter([](const QByteArray &one) { return one.startsWith("NOTIFY /other "); }); };
        QTRY_VERIFY(!told().empty());
        const auto act = [&](const QByteArray &name, const QByteArray &with) {
            return dlna.answer({"POST", "/control/AVTransport", {{"soapaction", "x"}},
                                "<s:Envelope xmlns:s=\"e\"><s:Body><u:" + name + " xmlns:u=\"urn:schemas-upnp-org:service:AVTransport:1\"><InstanceID>0</InstanceID>" + with + "</u:" + name + "></s:Body></s:Envelope>"}, other);
        };
        QVERIFY(act("SetAVTransportURI", "<CurrentURI>http://192.0.2.7/c.mp4</CurrentURI><CurrentURIMetaData></CurrentURIMetaData>").startsWith("HTTP/1.1 200"));
        QVERIFY(act("Play", "<Speed>1</Speed>").startsWith("HTTP/1.1 200"));
        home.guests.answer(true);
        home.player.seen();
        home.player.event(R"({"event":"property-change","name":"duration","data":3723})");
        QVERIFY(act("GetTransportInfo", {}).contains("PLAYING"));
        QTest::qWait(600);
        for (auto all = told(); const QByteArray &one : all)
            QVERIFY2(!one.contains("PLAYING") && !one.contains("1:02:03"), one);
    }

    void closed()
    {
        Home home;
        const quint16 port = home.door.dlnaPort();
        Fsender phone(home.door.fcastPort());
        QTRY_VERIFY(!phone.heard.isEmpty());
        home.door.setOpen(false);
        QTRY_COMPARE(phone.socket.state(), QAbstractSocket::UnconnectedState);
        QTcpSocket late;
        late.connectToHost(QHostAddress::LocalHost, port);
        QVERIFY(!late.waitForConnected(1000));
    }

    /// What was sent must not be able to say anything but an address.
    /// A film whose list of parts is sent along, rather than an address.
    void listAsText()
    {
        Pretend player;
        Item item;
        item.mime = u"application/vnd.apple.mpegurl"_s;
        item.content = "#EXTM3U\n";
        player.play(item);
        const QStringList loads = player.told.filter(u"loadfile"_s);
        QCOMPARE(loads.size(), 1);
        QVERIFY(loads[0].contains(u"hex://234558544d33550a"_s));
        QVERIFY(loads[0].contains(u"\"demuxer-lavf-format\":\"hls\""_s));
    }

    /// A live screen that is late catches up, and nothing sent can set its speed.
    void liveScreen()
    {
        Pretend player;
        Item item;
        item.url = QUrl(u"http://192.0.2.7:9/whep"_s);
        item.mime = u"application/x-whep"_s;
        player.play(item);
        player.seen();
        const auto at = [&player](double shown, double come) {
            player.event(QByteArray("{\"event\":\"property-change\",\"name\":\"duration\",\"data\":" + QByteArray::number(come) + '}'));
            player.event(QByteArray("{\"event\":\"property-change\",\"name\":\"time-pos\",\"data\":" + QByteArray::number(shown) + '}'));
        };
        at(0.5, 0.6);
        player.setSpeed(3);
        QVERIFY(!player.wasTold(u"\"speed\""_s));
        at(1.3, 4);
        QVERIFY(player.told.last().contains(u"\"speed\",1.5"_s));
        at(5, 5.5);
        QCOMPARE(player.told.filter(u"\"speed\""_s).size(), 1);
        at(5.9, 6);
        QVERIFY(player.told.last().contains(u"\"speed\",1]"_s));
        QCOMPARE(player.speed(), 1.0);
    }

    /// Back ends a computer's screen also while nothing has come from it, and what waits for that does
    /// not hold it up. Two short scripts stand in for GStreamer and mpv.
    void backBeforeTheScreen()
    {
        QTemporaryDir folder;
        for (const auto &[name, does] : {std::pair{u"gst-launch-1.0"_s, "exec sleep 40"}, {u"mpv"_s, "exit 7"}}) {
            QFile file(folder.filePath(name));
            QVERIFY(file.open(QFile::WriteOnly));
            file.write(QByteArray("#!/bin/sh\n") + does + '\n');
            file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        }
        Item item;
        item.url = QUrl(u"http://192.0.2.7:9/whep"_s);
        item.mime = u"application/x-whep"_s;
        // What runs in the cell, without the cell, and with a folder of its own for /tmp.
        QStringList line = Player::command(item, u"keys"_s, u"screen"_s);
        line = line.sliced(line.indexOf(u"--"_s) + 1);
        line.replaceInStrings(u"/tmp/screen"_s, folder.filePath(u"screen"_s));
        QProcess run;
        auto with = QProcessEnvironment::systemEnvironment();
        with.insert(u"PATH"_s, folder.path() + u':' + qEnvironmentVariable("PATH"));
        run.setProcessEnvironment(with);
        run.setProcessChannelMode(QProcess::ForwardedChannels);
        // They end together there. Here nobody else ends the one that waits.
        run.setChildProcessModifier([] { ::setpgid(0, 0); });
        run.start(line.takeFirst(), line);
        QVERIFY(run.waitForStarted());
        const auto group = pid_t(run.processId());
        const bool ended = run.waitForFinished(20000);
        ::kill(-group, SIGKILL);
        QVERIFY(ended);
        QCOMPARE(run.exitCode(), Player::endedByHand);
    }

    void lockedIn()
    {
        Item item;
        item.url = QUrl(u"http://192.0.2.7:9/x\" ! filesrc location=/etc/passwd ! '$(id)`id`"_s);
        item.mime = u"application/x-whep"_s;
        const QStringList line = Player::command(item, u"keys"_s, u"screen"_s);
        const auto where = std::find_if(line.begin(), line.end(), [](const QString &one) { return one.startsWith("http"_L1); });
        QVERIFY(where != line.end());
        for (const QChar bad : u" !\"'$`();"_s)
            QVERIFY2(!where->contains(bad), qPrintable(*where));
        // The session's sound service would be a way out.
        QVERIFY(line.filter(u"/pulse"_s).isEmpty() && line.filter(u"/crumpet-cast-sound"_s).size() == 1);
        QVERIFY(line.contains(u"--unshare-all"_s) && line.contains(u"--clearenv"_s));
        QVERIFY(!line.contains(QDir::homePath()));
    }
};
QTEST_GUILESS_MAIN(Ways)
#include "ways.moc"
