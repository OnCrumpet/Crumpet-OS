// The door, with a device that knows the code, others that don't, and pages from elsewhere.
#include "../src/door.h"
#include "../src/guest.h"
#include "../src/keeper.h"
#include <QDir>
#include <QJsonDocument>
#include <QSemaphore>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QWebSocket>
#include <QtEndian>
#include <sodium.h>
using namespace Qt::StringLiterals;

/// Does what page/movein.js does.
struct Old {
    QWebSocket socket;
    QByteArray mine = Seal::random(32), show = QByteArray(32, 0), in, out;
    quint64 sent = 0, got = 0;
    QList<QJsonObject> heard;
    QString why;
    bool open = false, closed = false;

    static unsigned char *raw(QByteArray &bytes) { return reinterpret_cast<unsigned char *>(bytes.data()); }
    static QByteArray count(quint64 n)
    {
        QByteArray nonce(24, 0);
        qToLittleEndian(n, nonce.data());
        return nonce;
    }
    QByteArray seal(QByteArray plain)
    {
        QByteArray sealed(plain.size() + 16, 0), nonce = count(sent++);
        crypto_secretbox_easy(raw(sealed), raw(plain), plain.size(), raw(nonce), raw(out));
        return sealed;
    }
    void hello(const QString &who) { socket.sendTextMessage(QString::fromUtf8(QJsonDocument(QJsonObject{{u"who"_s, who}, {u"key"_s, QString::fromLatin1(show.toBase64())}}).toJson())); }
    void say(const QJsonObject &what) { socket.sendBinaryMessage(seal(QJsonDocument(what).toJson())); }
    void part(const QByteArray &bytes) { socket.sendBinaryMessage(seal('\x01' + bytes)); }
    void file(int i, const QString &path, const QByteArray &what, const QString &shelf = u"documents"_s)
    {
        say({{u"t"_s, u"file"_s}, {u"i"_s, i}, {u"shelf"_s, shelf}, {u"path"_s, path}, {u"size"_s, what.size()}, {u"when"_s, 0}});
        for (qsizetype at = 0; at < what.size(); at += Guest::partSize)
            part(what.sliced(at, std::min<qsizetype>(Guest::partSize, what.size() - at)));
    }

    Old(const QString &address, const QString &who, const QByteArray &secret, const QByteArray &origin = {}, const QString &name = u"Windows computer"_s)
    {
        crypto_scalarmult_base(raw(show), raw(mine));
        QObject::connect(&socket, &QWebSocket::disconnected, &socket, [this] { closed = true; why = socket.closeReason(); });
        QObject::connect(&socket, &QWebSocket::errorOccurred, &socket, [this] { closed = true; });
        QObject::connect(&socket, &QWebSocket::connected, &socket, [this, who] {
            open = true;
            if (!who.isEmpty())
                hello(who);
        });
        QObject::connect(&socket, &QWebSocket::textMessageReceived, &socket, [this, secret, name](const QString &text) {
            QByteArray theirs = QByteArray::fromBase64(QJsonDocument::fromJson(text.toUtf8())[u"key"].toString().toLatin1()), shared(32, 0), keys(64, 0);
            QCOMPARE(crypto_scalarmult(raw(shared), raw(mine), raw(theirs)), 0);
            QByteArray all = "crumpet-remote keys " + secret + shared + show + theirs;
            crypto_hash_sha512(raw(keys), raw(all), all.size());
            out = keys.first(32);
            in = keys.sliced(32);
            say({{u"t"_s, u"hello"_s}, {u"name"_s, name}});
        });
        QObject::connect(&socket, &QWebSocket::binaryMessageReceived, &socket, [this](QByteArray sealed) {
            QByteArray plain(sealed.size() - 16, 0), nonce = count(got++);
            QCOMPARE(crypto_secretbox_open_easy(raw(plain), raw(sealed), sealed.size(), raw(nonce), raw(in)), 0);
            heard << QJsonDocument::fromJson(plain).object();
        });
        QNetworkRequest ask(QUrl(u"ws://%1/talk"_s.arg(address)));
        ask.setRawHeader("Origin", origin.isEmpty() ? "http://" + address.toLatin1() : origin);
        socket.open(ask);
    }
    /// Whether the door has seen it too, not only the system. It answers this by itself.
    bool answered()
    {
        if (!pinged) {
            pinged = true;
            QObject::connect(&socket, &QWebSocket::pong, &socket, [this] { ponged = true; });
            socket.ping();
        }
        return ponged;
    }
    bool pinged = false, ponged = false;
    bool isIn() const { return !heard.isEmpty() && heard.first()[u"t"] == u"in"_s; }
    QByteArray key() const { return QByteArray::fromBase64(heard.first()[u"key"].toString().toLatin1()); }
    QList<QJsonObject> all(const QString &what) const
    {
        QList<QJsonObject> some;
        std::copy_if(heard.begin(), heard.end(), std::back_inserter(some), [&](const QJsonObject &one) { return one[u"t"] == what; });
        return some;
    }
};

class TalkTest : public QObject
{
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_home;
    std::unique_ptr<Door> m_door;
    static inline QSemaphore s_disk{1}; ///< Whoever takes it makes the disk wait.
    static inline bool s_waits = false;
    static void disk(bool works)
    {
        s_waits = !works;
        works ? s_disk.release() : s_disk.acquire();
    }
    static inline std::atomic<int> s_asked = 0; ///< how often something waited for the disk, or got through
    static QJsonArray one(int i, const QString &path) { return {QJsonObject{{u"i"_s, i}, {u"shelf"_s, u"documents"_s}, {u"path"_s, path}, {u"size"_s, 3}, {u"when"_s, 5}}}; }
    QByteArray secret() const { return Seal::secretOf(decide::readCode(m_door->shownCode())); }
    QByteArray read(const QString &path) const
    {
        QFile file(m_home->filePath(path));
        return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray("(not there)");
    }
    QByteArray ask(const QByteArray &what)
    {
        QTcpSocket socket;
        const QString address = m_door->address();
        socket.connectToHost(address.section(u':', 0, 0), address.section(u':', 1).toUShort());
        QSignalSpy end(&socket, &QTcpSocket::disconnected);
        socket.write(what);
        end.wait(3000);
        return socket.readAll();
    }
private Q_SLOTS:
    void init()
    {
        m_home = std::make_unique<QTemporaryDir>();
        qputenv("HOME", m_home->path().toUtf8()); // What arrives must not end up in anyone's own folders.
        for (const char *name : {"XDG_CONFIG_HOME", "XDG_DATA_HOME"})
            qunsetenv(name);
        QVERIFY(Seal::begin());
        Keeper::sync = [](int) {
            ++s_asked;
            s_disk.acquire();
            s_disk.release();
            return true;
        };
        s_asked = 0;
        Guest::mostWaiting = 64LL * 1024 * 1024;
        Guest::patience = 10'000;
        Guest::pulse = 20'000;
        Guest::goodbye = 2000;
        Door::codeLasts = 600'000;
        Keeper::room = [](const QString &) { return 100 * Keeper::leaveFree; };
        m_door = std::make_unique<Door>(QStringLiteral(HERE "/page"), QStringLiteral(HERE "/words"));
        m_door->useOnly(QHostAddress(QHostAddress::LocalHost));
        m_door->setShowing(true);
    }
    void cleanup()
    {
        // A test that failed may have left the disk waiting, and the door with it.
        if (s_waits)
            disk(true);
        m_door.reset();
    }

    void aCodeLetsInOneDeviceOnce()
    {
        const QByteArray code = secret();
        Old old(m_door->address(), u"code"_s, code);
        QTRY_VERIFY(old.isIn());
        QCOMPARE(m_door->guest(), u"Windows computer"_s);
        QVERIFY(m_door->shownCode().isEmpty() && m_door->link().isEmpty()); // One at a time.
        Old late(m_door->address(), u"code"_s, code);
        QTRY_COMPARE(late.why, u"code"_s);
        QVERIFY(!late.isIn() && !old.closed);
        // Let go on the screen, it can't come back with its key.
        const QByteArray key = old.key();
        // One more, that waits for its time.
        Old spare(m_door->address(), {}, key);
        QTRY_VERIFY(spare.open);
        QTRY_COMPARE(spare.answered(), true);
        m_door->another();
        spare.hello(u"again"_s);
        QTRY_COMPARE(spare.why, u"unknown"_s);
        QTRY_COMPARE(old.why, u"another"_s);
        QTRY_VERIFY(!m_door->shownCode().isEmpty());
        QVERIFY(secret() != code);
        Old back(m_door->address(), u"again"_s, key);
        QTRY_COMPARE(back.why, u"unknown"_s);
    }
    void whoeverDoesNotKnowTheCodeCanDoNothing()
    {
        Old guess(m_door->address(), u"code"_s, Seal::secretOf(u"00000000"_s));
        Old again(m_door->address(), u"again"_s, Seal::random(32));
        Old empty(m_door->address(), u"again"_s, {});
        Old page(m_door->address(), u"code"_s, secret(), "http://attacker.example");
        // Even with the right words, but not sealed.
        QWebSocket plain;
        bool closed = false;
        connect(&plain, &QWebSocket::connected, this, [&] { plain.sendBinaryMessage(R"({"t":"file","i":1,"shelf":"documents","path":"a","size":0,"when":0})"); });
        connect(&plain, &QWebSocket::disconnected, this, [&] { closed = true; });
        QNetworkRequest ask(QUrl(u"ws://%1/talk"_s.arg(m_door->address())));
        ask.setRawHeader("Origin", "http://" + m_door->address().toLatin1());
        plain.open(ask);
        QTRY_COMPARE(guess.why, u"code"_s);
        QTRY_COMPARE(again.why, u"unknown"_s);
        QTRY_COMPARE(empty.why, u"unknown"_s);
        QTRY_VERIFY(page.closed);
        QTRY_VERIFY(closed);
        for (const Old *one : {&guess, &again, &empty, &page})
            QVERIFY(one->heard.isEmpty());
        QVERIFY(m_door->guest().isEmpty());
        QVERIFY(!QDir(m_home->filePath(u"Documents"_s)).exists());
    }
    void aCodeThatLeftTheScreenIsWorthNothing()
    {
        const QByteArray code = secret();
        Old early(m_door->address(), {}, code); // Knocks while it is there, and says it only later.
        QTRY_VERIFY(early.open);
        QTRY_VERIFY(early.answered());
        m_door->setShowing(false);
        QVERIFY(m_door->link().isEmpty());
        early.hello(u"code"_s);
        QTRY_COMPARE(early.why, u"code"_s);
        QVERIFY(!early.isIn());
        Old old(m_door->address(), u"code"_s, code);
        QTRY_COMPARE(old.why, u"code"_s);
        QVERIFY(!old.isIn());
    }
    void filesArriveAndGoOnAfterTheNetworkWasGone()
    {
        auto old = std::make_unique<Old>(m_door->address(), u"code"_s, secret());
        QTRY_VERIFY(old->isIn());
        const QByteArray film = Seal::random(600 * 1000);
        old->say({{u"t"_s, u"list"_s}, {u"files"_s, QJsonArray{QJsonObject{{u"i"_s, 1}, {u"shelf"_s, u"documents"_s}, {u"path"_s, u"a"_s}, {u"size"_s, 3}, {u"when"_s, 5}}}}});
        QTRY_COMPARE(old->all(u"want"_s).size(), 1);
        QCOMPARE(old->all(u"want"_s)[0][u"want"].toArray(), QJsonArray({1}));
        old->say({{u"t"_s, u"sum"_s}, {u"files"_s, 3}, {u"bytes"_s, 2 * film.size() + 3}});
        old->file(1, u"a"_s, "abc");
        old->file(2, u"../out"_s, "abc");
        old->file(3, u"Films/film.mp4"_s, film, u"videos"_s);
        QTRY_COMPARE(old->all(u"refused"_s).size(), 1);
        QCOMPARE(old->all(u"refused"_s)[0][u"i"].toInt(), 2);
        QTRY_COMPARE(m_door->filesHere(), 2);
        QCOMPARE(read(u"Videos/Films/film.mp4"_s), film);
        QCOMPARE(m_door->property("files").toInt(), 3);
        QVERIFY(m_door->share() > 0.45 && m_door->share() < 0.55);
        QVERIFY(!m_door->isResting());

        // Half of the next one, then nothing.
        const QByteArray key = old->key();
        old->say({{u"t"_s, u"file"_s}, {u"i"_s, 4}, {u"shelf"_s, u"documents"_s}, {u"path"_s, u"half"_s}, {u"size"_s, 6}, {u"when"_s, 0}});
        old->part("abc");
        QTRY_COMPARE(old->all(u"got"_s).size(), 6);
        old->socket.abort();
        QTRY_VERIFY(!m_door->isHere());
        QTRY_VERIFY(!QFile::exists(m_home->filePath(u"Documents/.crumpet-movein"_s))); // What was half there is gone.
        QCOMPARE(m_door->guest(), u"Windows computer"_s);
        QVERIFY(!m_door->shownCode().isEmpty());
        Old back(m_door->address(), u"again"_s, key);
        QTRY_VERIFY(back.isIn());
        back.file(4, u"half"_s, "abcdef");
        QTRY_COMPARE(m_door->filesHere(), 3); // and those of before
        QCOMPARE(read(u"Documents/half"_s), "abcdef");
        back.say({{u"t"_s, u"left"_s}, {u"count"_s, 7}, {u"first"_s, QJsonArray{QJsonObject{{u"name"_s, u"x"_s}, {u"why"_s, u"unread"_s}}}}});
        QTRY_COMPARE(m_door->property("leftCount").toInt(), 7);
        QCOMPARE(m_door->property("left").toList(), QVariantList({QVariantMap{{u"name"_s, u"x"_s}, {u"why"_s, u"unread"_s}}}));
        back.say({{u"t"_s, u"rest"_s}});
        QTRY_VERIFY(m_door->isResting());
        QVERIFY(!QFile::exists(m_home->filePath(u"Documents/.crumpet-movein"_s)));
    }
    void answersFromBeforeAreNotForTheNextOne()
    {
        Old old(m_door->address(), u"code"_s, secret());
        QTRY_VERIFY(old.isIn());
        const QByteArray key = old.key();
        disk(false);
        old.file(1, u"a"_s, "abc");
        QTRY_COMPARE(s_asked.load(), 1); // The keeper waits for the disk now.
        old.say({{u"t"_s, u"list"_s}, {u"files"_s, one(2, u"b"_s)}});
        QTRY_VERIFY(old.answered());
        old.socket.abort();
        QTRY_VERIFY(!m_door->isHere());
        Old back(m_door->address(), u"again"_s, key);
        QTRY_VERIFY(m_door->isHere());
        QTRY_VERIFY(back.answered());
        QVERIFY(!back.isIn());
        disk(true);
        QTRY_VERIFY(back.isIn());
        QCOMPARE(m_door->filesHere(), 1);
        back.say({{u"t"_s, u"list"_s}, {u"files"_s, one(3, u"c"_s)}});
        QTRY_COMPARE(back.heard.size(), 2);
        QCOMPARE(back.heard[1][u"want"].toArray(), QJsonArray({3}));
        // The same one once more, before the last connection was missed.
        Old twice(m_door->address(), u"again"_s, key);
        QTRY_VERIFY(twice.isIn());
        QTRY_COMPARE(back.why, u"another"_s);
        QVERIFY(m_door->isHere());
        // Another device starts from nothing.
        m_door->another();
        QTRY_VERIFY(!m_door->shownCode().isEmpty());
        Old next(m_door->address(), u"code"_s, secret(), {}, u"Mac"_s);
        QTRY_VERIFY(next.isIn());
        QCOMPARE(m_door->filesHere(), 0);
        QCOMPARE(m_door->guest(), u"Mac"_s);
        QCOMPARE(next.heard.size(), 1);
        // One whose last file is not on the disk yet goes, and the next one comes. It is kept, and only
        // the one who brought it could have been told.
        // Several others come and go while the disk makes everyone wait.
        disk(false);
        next.file(0, u"d"_s, "abc");
        QTRY_COMPARE(next.all(u"got"_s).size(), 1);
        m_door->another();
        QTRY_VERIFY(!m_door->shownCode().isEmpty());
        for (int i = 0; i < 2; ++i) {
            Old brief(m_door->address(), u"code"_s, secret());
            QTRY_VERIFY(m_door->isHere());
            brief.socket.abort();
            QTRY_VERIFY(!m_door->isHere());
        }
        Old last(m_door->address(), u"code"_s, secret());
        QTRY_VERIFY(m_door->isHere());
        QTRY_VERIFY(last.answered());
        disk(true);
        QTRY_VERIFY(last.isIn());
        last.say({{u"t"_s, u"list"_s}, {u"files"_s, one(5, u"e"_s)}});
        QTRY_COMPARE(last.all(u"want"_s).size(), 1);
        QCOMPARE(last.heard.size(), 2);
        QCOMPARE(m_door->filesHere(), 0);
        QCOMPARE(read(u"Documents/d"_s), "abc");
    }
    void whatTheOldDeviceCannotReadOnGoesAway()
    {
        Old old(m_door->address(), u"code"_s, secret());
        QTRY_VERIFY(old.isIn());
        old.say({{u"t"_s, u"file"_s}, {u"i"_s, 1}, {u"shelf"_s, u"documents"_s}, {u"path"_s, u"half"_s}, {u"size"_s, 6}, {u"when"_s, 0}});
        old.part("abc");
        QTRY_COMPARE(old.all(u"got"_s).size(), 1);
        QVERIFY(QDir(m_home->filePath(u"Documents/.crumpet-movein"_s)).exists());
        old.say({{u"t"_s, u"stop"_s}});
        QTRY_VERIFY(!QDir(m_home->filePath(u"Documents/.crumpet-movein"_s)).exists());
    }
    void whoeverFallsSilentIsLetGo()
    {
        Guest::patience = 300;
        Guest::pulse = 500;
        Guest::goodbye = 200;
        Old mute(m_door->address(), {}, {});
        QTRY_COMPARE(mute.why, u"slow"_s);
        // Between these two is a wire that can lose one direction: then it is not asked any more whether
        // it is still there, and doesn't answer.
        const QString door = m_door->address();
        QTcpServer wire;
        QVERIFY(wire.listen(QHostAddress::LocalHost));
        const QString wired = u"127.0.0.1:%1"_s.arg(wire.serverPort());
        bool lost = false;
        connect(&wire, &QTcpServer::newConnection, &wire, [&] {
            QTcpSocket *here = wire.nextPendingConnection(), *there = new QTcpSocket(here);
            there->connectToHost(door.section(u':', 0, 0), door.section(u':', 1).toUShort());
            QVERIFY(there->waitForConnected(3000));
            connect(here, &QTcpSocket::readyRead, there, [=] { there->write(here->readAll().replace(wired.toLatin1(), door.toLatin1())); });
            connect(there, &QTcpSocket::readyRead, here, [=, &lost] { if (const QByteArray some = there->readAll(); !lost) here->write(some); });
            connect(there, &QTcpSocket::disconnected, here, &QTcpSocket::disconnectFromHost);
        });
        Old old(wired, u"code"_s, secret());
        QTRY_VERIFY(old.isIn());
        lost = true;
        // As long as something comes from it, it is there. If not, it would be gone after two pulses and
        // the time it gets to say goodbye.
        QElapsedTimer since;
        for (since.start(); since.elapsed() < 2 * (2 * Guest::pulse + Guest::goodbye);) {
            old.say({{u"t"_s, u"nothing"_s}});
            QTest::qWait(20);
        }
        QVERIFY(m_door->isHere());
        QTRY_VERIFY(!m_door->isHere());
    }
    void aCodeGetsOldOnTheScreen()
    {
        m_door.reset();
        Door::codeLasts = 200;
        m_door = std::make_unique<Door>(QStringLiteral(HERE "/page"), QStringLiteral(HERE "/words"));
        m_door->useOnly(QHostAddress(QHostAddress::LocalHost));
        m_door->setShowing(true);
        const QByteArray code = secret();
        QTRY_VERIFY(secret() != code);
        Old old(m_door->address(), u"code"_s, code);
        QTRY_COMPARE(old.why, u"code"_s);
    }
    void programsOnThisDeviceAreNotLetIn()
    {
        const QHostAddress cable(u"192.168.1.20"_s), wifi(u"192.168.2.20"_s), other(u"192.168.1.30"_s);
        const QList<decide::Net> nets = {{cable, 24}, {wifi, 24}};
        QVERIFY(Door::isOwn(cable, cable, nets));
        QVERIFY(Door::isOwn(wifi, cable, nets));
        QVERIFY(Door::isOwn(QHostAddress(u"::ffff:192.168.2.20"_s), cable, nets));
        QVERIFY(Door::isOwn(QHostAddress(QHostAddress::LocalHost), cable, nets));
        QVERIFY(!Door::isOwn(other, cable, nets));
    }
    void onlyAFewCanKnockAtOnce()
    {
        const QString address = m_door->address();
        std::vector<std::unique_ptr<QTcpSocket>> many;
        for (int i = 0; i < 14; ++i) {
            many.push_back(std::make_unique<QTcpSocket>());
            many.back()->connectToHost(address.section(u':', 0, 0), address.section(u':', 1).toUShort());
            QVERIFY(many.back()->waitForConnected(3000));
        }
        const auto open = [&] { return std::count_if(many.begin(), many.end(), [](const auto &socket) { return socket->state() == QTcpSocket::ConnectedState; }); };
        QTRY_COMPARE(open(), 12);
    }
    void whatWasHeardCannotBeSentAgain()
    {
        Old old(m_door->address(), u"code"_s, secret());
        QTRY_VERIFY(old.isIn());
        const QByteArray once = old.seal(R"({"t":"file","i":1,"shelf":"documents","path":"a","size":0,"when":0})");
        old.socket.sendBinaryMessage(once);
        old.socket.sendBinaryMessage(once);
        QTRY_COMPARE(old.why, u"odd"_s);
    }
    void whatADeviceCallsItselfIsNotShown()
    {
        Old old(m_door->address(), u"code"_s, secret(), {}, u"<b>Call 555 to unlock</b>"_s);
        QTRY_VERIFY(old.isIn());
        QCOMPARE(m_door->guest(), u"Old device"_s);
    }
    void nobodyCanFillTheMemory()
    {
        Old old(m_door->address(), u"code"_s, secret());
        QTRY_VERIFY(old.isIn());
        QJsonArray many;
        for (int i = 0; i < 501; ++i)
            many << QJsonObject{{u"i"_s, i}};
        old.say({{u"t"_s, u"list"_s}, {u"files"_s, many}});
        QTRY_COMPARE(old.why, u"odd"_s);
        // Faster than the disk is one thing, without an end another.
        QTRY_VERIFY(!m_door->shownCode().isEmpty());
        Guest::mostWaiting = 5LL * 1024 * 1024;
        Old fast(m_door->address(), u"code"_s, secret());
        QTRY_VERIFY(fast.isIn());
        disk(false);
        fast.file(1, u"a"_s, "abc");
        QTRY_COMPARE(s_asked.load(), 1);
        const QByteArray part(Guest::partSize, 'a');
        for (int i = 0; i < 40 && !fast.closed; ++i) {
            fast.part(part);
            QCoreApplication::processEvents();
        }
        QTRY_COMPARE_WITH_TIMEOUT(fast.why, u"odd"_s, 20000);
        disk(true);
        // Nor with anything else, be it long or nothing at all.
        QJsonArray names, empty;
        for (int i = 0; i < 500; ++i)
            empty << QJsonObject();
        for (int i = 0; i < 500; ++i)
            names << QJsonObject{{u"i"_s, i}, {u"path"_s, QString(3500, u'a')}};
        const auto json = [](const QJsonObject &what) { return QJsonDocument(what).toJson(QJsonDocument::Compact); };
        for (const auto &[what, limit, often] : {std::tuple{json({{u"t"_s, u"file"_s}, {u"path"_s, QString(3500, u'a')}}), 100'000, 100},
                                                 {json({{u"t"_s, u"stop"_s}}), 100'000, 1000}, {QByteArray("\x01"), 100'000, 1000},
                                                 {json({{u"t"_s, u"list"_s}, {u"files"_s, empty}}), 2'000'000, 12}, {json({{u"t"_s, u"list"_s}, {u"files"_s, names}}), 5'000'000, 6}}) {
            QTRY_VERIFY(!m_door->shownCode().isEmpty());
            Guest::mostWaiting = limit;
            Old other(m_door->address(), u"code"_s, secret());
            QTRY_VERIFY_WITH_TIMEOUT(other.isIn(), 20000); // Once what the one before left is looked at.
            s_asked = 0;
            disk(false);
            other.file(1, u"b"_s, "abc");
            QTRY_COMPARE(s_asked.load(), 1);
            for (int i = 0; i < often && !other.closed; ++i)
                other.socket.sendBinaryMessage(other.seal(what));
            QTRY_COMPARE_WITH_TIMEOUT(other.why, u"odd"_s, 20000);
            disk(true);
        }
        // Before it came in, a device has only a line to say.
        QTRY_VERIFY(!m_door->shownCode().isEmpty());
        QWebSocket stranger;
        bool closed = false;
        // It would be right, but for its length.
        const QString hello = uR"({"who":"code","key":"%1"})"_s.arg(QString::fromLatin1(QByteArray(32, 9).toBase64()));
        connect(&stranger, &QWebSocket::connected, this, [&] { stranger.sendTextMessage(hello + QString(5000, u' ')); });
        connect(&stranger, &QWebSocket::disconnected, this, [&] { closed = true; });
        QNetworkRequest ask(QUrl(u"ws://%1/talk"_s.arg(m_door->address())));
        ask.setRawHeader("Origin", "http://" + m_door->address().toLatin1());
        stranger.open(ask);
        QTRY_VERIFY(closed);
    }
    void aListIsOnlyWhatItShouldBe()
    {
        const QJsonArray odd{QJsonObject{{u"i"_s, 7}, {u"shelf"_s, u"music"_s}, {u"path"_s, u"a"_s}, {u"size"_s, 5}, {u"when"_s, 6}, {u"more"_s, QJsonArray{QJsonArray{0}}}},
                             QJsonArray{QJsonArray{0}, QJsonArray{0}}, QJsonObject{{u"path"_s, QString(9000, u'a')}, {u"shelf"_s, QJsonArray{1}}}};
        QCOMPARE(Guest::plainList(odd), QJsonArray({QJsonObject{{u"i"_s, 7}, {u"shelf"_s, u"music"_s}, {u"path"_s, u"a"_s}, {u"size"_s, 5}, {u"when"_s, 6}},
                                                    QJsonObject{{u"i"_s, 0}, {u"shelf"_s, u""_s}, {u"path"_s, u""_s}, {u"size"_s, -1}, {u"when"_s, 0}},
                                                    QJsonObject{{u"i"_s, 0}, {u"shelf"_s, u""_s}, {u"path"_s, QString(4000, u'a')}, {u"size"_s, -1}, {u"when"_s, 0}}}));
    }
    void whoeverDoesNotListenIsLetGo()
    {
        const QString door = m_door->address();
        QTcpServer wire;
        QVERIFY(wire.listen(QHostAddress::LocalHost));
        const QString wired = u"127.0.0.1:%1"_s.arg(wire.serverPort());
        bool deaf = false;
        connect(&wire, &QTcpServer::newConnection, &wire, [&] {
            QTcpSocket *here = wire.nextPendingConnection(), *there = new QTcpSocket(here);
            there->setReadBufferSize(4096); // What is not taken from it stays with the door.
            there->connectToHost(door.section(u':', 0, 0), door.section(u':', 1).toUShort());
            QVERIFY(there->waitForConnected(3000));
            connect(here, &QTcpSocket::readyRead, there, [=] { there->write(here->readAll().replace(wired.toLatin1(), door.toLatin1())); });
            connect(there, &QTcpSocket::readyRead, here, [=, &deaf] { if (!deaf) here->write(there->readAll()); });
        });
        Old old(wired, u"code"_s, secret());
        QTRY_VERIFY(old.isIn());
        deaf = true;
        // Each of these gets an answer.
        QElapsedTimer since;
        for (since.start(); m_door->isHere() && since.elapsed() < 40000;) {
            for (int i = 0; i < 500; ++i)
                old.part({});
            QTest::qWait(1);
        }
        QVERIFY(!m_door->isHere());
    }
    void whatElseABrowserMayAsk()
    {
        const QByteArray host = "\r\nHost: " + m_door->address().toLatin1() + "\r\n\r\n";
        const QByteArray page = ask("GET / HTTP/1.1" + host);
        QVERIFY(page.startsWith("HTTP/1.1 200 "));
        QVERIFY(page.contains("default-src 'none'"));
        // The page itself gives nothing away.
        QVERIFY(!page.contains(decide::readCode(m_door->shownCode()).toLatin1()));
        QVERIFY(ask("GET /sort.js HTTP/1.1" + host).contains("holdsPasswords"));
        QVERIFY(ask("GET /words/de.json HTTP/1.1" + host).contains("Umzug"));
        for (const QByteArray path : {"/../src/door.cpp", "/words/../../src/door.cpp", "/words/en.json", "/words"})
            QVERIFY2(ask("GET " + path + " HTTP/1.1" + host).startsWith("HTTP/1.1 404 "), path);
        QVERIFY(ask("POST / HTTP/1.1" + host).startsWith("HTTP/1.1 405 "));
        QVERIFY(ask("GET / HTTP/1.1\r\nHost: tv.attacker.example\r\n\r\n").startsWith("HTTP/1.1 403 "));
        QVERIFY(ask("nonsense\r\n\r\n").startsWith("HTTP/1.1 400 "));
    }
};
QTEST_GUILESS_MAIN(TalkTest)
#include "talk.moc"
