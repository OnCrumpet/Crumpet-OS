// Senders that ask in the ways of DLNA and FCast, over a real connection. The one at the TV and
// what shows the film are played by the test.
#include "dlna.h"
#include "door.h"
#include "fcast.h"
#include "kids.h"
#include "stage.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>
using namespace Qt::StringLiterals;

/// In place of mpv: writes down what it is told.
struct Pretend : Player {
    Pretend() : Player(u"keys"_s) { }
    bool begin(const Item &) override { ++started; return true; }
    void say(const QJsonArray &what) override { told << QString::fromUtf8(QJsonDocument(what).toJson(QJsonDocument::Compact)); }
    void event(const char *json) { hear(QJsonDocument::fromJson(json).object()); }
    void seen() { event(R"({"event":"start-file"})"); event(R"({"event":"playback-restart"})"); }
    bool wasTold(const QString &part) const { return told.filter(part).size() > 0; }
    QStringList told;
    int started = 0;
};

struct Home {
    QTemporaryDir folder;
    QLocalServer family;
    QByteArray who = "grown";
    bool answers = true;
    Kids kids;
    Guests guests;
    Pretend player;
    Stage stage;
    Door door;
    QString trouble;

    explicit Home(bool children = false)
        : kids(folder.filePath(u"family"_s)), guests(&kids), stage(&guests, &player, &kids), door(&stage, u"Den"_s, u"12345678-aaaa"_s)
    {
        if (children) {
            family.listen(folder.filePath(u"family"_s));
            QObject::connect(&family, &QLocalServer::newConnection, &family, [this] {
                QLocalSocket *line = family.nextPendingConnection();
                QObject::connect(line, &QLocalSocket::readyRead, line, [this, line] {
                    if (answers)
                        line->write("{\"who\":" + (who == "null" ? who : '"' + who + '"') + ",\"children\":[]}\n");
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
        home.player.seen();
        QVERIFY(home.stage.busy());
        // The child gets the remote while the film goes on.
        home.who = "c1";
        QTRY_VERIFY_WITH_TIMEOUT(!home.stage.busy(), 8000);
        QCOMPARE(home.guests.allowed(), 0);
        // No answer is no yes.
        Home broken(true);
        broken.answers = false;
        Fsender other(broken.door.fcastPort());
        other.film();
        QTRY_VERIFY(other.last(9)[u"message"].toString().contains(u"child"_s));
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
        QVERIFY(player.told.last().contains(u"hex://234558544d33550a"_s));
        QVERIFY(player.told.last().contains(u"\"demuxer-lavf-format\":\"hls\""_s));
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
        QVERIFY(line.contains(u"--unshare-all"_s) && line.contains(u"--clearenv"_s));
        QVERIFY(!line.contains(QDir::homePath()));
    }
};
QTEST_GUILESS_MAIN(Ways)
#include "ways.moc"
