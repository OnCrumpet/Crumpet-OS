// The server with phones that are paired, phones that are not, and pages from elsewhere. What
// would be pressed is only written down here.
#include "../src/arrivals.h"
#include "../src/disk.h"
#include "../src/family.h"
#include "../src/hands.h"
#include "../src/phones.h"
#include "../src/seal.h"
#include "../src/server.h"
#include "../src/visit.h"
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QPointer>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QScopeGuard>
#include <QSemaphore>
#include <QSignalSpy>
#include <QDir>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QThreadPool>
#include <QWebSocket>
#include <QtEndian>
#include <linux/input-event-codes.h>
#include <sodium.h>
#include <sys/stat.h>
using namespace Qt::StringLiterals;

static QStringList did;
class Hands::Kwin {};
Hands::Hands(QObject *parent) : QObject(parent) {}
Hands::~Hands() = default;
bool Hands::able() const { return true; }
void Hands::key(int code, bool down) { did << u"key %1 %2"_s.arg(code).arg(down); }
void Hands::type(const QString &text) { did << u"type "_s + text; }
void Hands::erase(int letters) { if (letters) did << u"erase %1"_s.arg(letters); }
void Hands::move(QPointF by) { did << u"move %1 %2"_s.arg(by.x()).arg(by.y()); }
void Hands::button(int code, bool down) { did << u"button %1 %2"_s.arg(code).arg(down); }
void Hands::scroll(QPointF by) { did << u"scroll %1 %2"_s.arg(by.x()).arg(by.y()); }

/// Does what page/remote.js does.
struct Handset {
    QWebSocket socket;
    QByteArray mine = Seal::random(32), show = QByteArray(32, 0), in, out;
    quint64 sent = 0, got = 0;
    QList<QJsonObject> heard;
    QString why, was, before;
    bool closed = false;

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
    void say(const QJsonObject &what) { socket.sendBinaryMessage(seal(QJsonDocument(what).toJson())); }

    Handset(const QString &address, const QString &who, const QByteArray &secret, const QByteArray &origin = {})
    {
        crypto_scalarmult_base(raw(show), raw(mine));
        QObject::connect(&socket, &QWebSocket::disconnected, &socket, [this] { closed = true; why = socket.closeReason(); });
        QObject::connect(&socket, &QWebSocket::errorOccurred, &socket, [this] { closed = true; });
        QObject::connect(&socket, &QWebSocket::connected, &socket, [this, who] {
            socket.sendTextMessage(QString::fromUtf8(QJsonDocument(QJsonObject{{u"who"_s, who}, {u"key"_s, QString::fromLatin1(show.toBase64())}}).toJson()));
        });
        QObject::connect(&socket, &QWebSocket::textMessageReceived, &socket, [this, secret](const QString &text) {
            QByteArray theirs = QByteArray::fromBase64(QJsonDocument::fromJson(text.toUtf8())[u"key"].toString().toLatin1()), shared(32, 0), keys(64, 0);
            QCOMPARE(crypto_scalarmult(raw(shared), raw(mine), raw(theirs)), 0);
            QByteArray all = "crumpet-remote keys " + secret + shared + show + theirs;
            crypto_hash_sha512(raw(keys), raw(all), all.size());
            out = keys.first(32);
            in = keys.sliced(32);
            say({{u"t"_s, u"hello"_s}, {u"was"_s, was}, {u"before"_s, before}});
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
    bool isIn() const { return !heard.isEmpty() && heard.first()[u"t"] == u"in"_s; }
};

class TalkTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_folder;
    std::unique_ptr<Phones> m_phones;
    std::unique_ptr<Hands> m_hands;
    std::unique_ptr<Server> m_server;
    QByteArray secret() const { return Seal::secretOf(decide::readCode(m_server->shownCode())); }
    QByteArray ask(const QByteArray &what)
    {
        QTcpSocket socket;
        const QString address = m_server->address();
        socket.connectToHost(address.section(u':', 0, 0), address.section(u':', 1).toUShort());
        QSignalSpy end(&socket, &QTcpSocket::disconnected);
        socket.write(what);
        end.wait(3000);
        return socket.readAll();
    }
private Q_SLOTS:
    void init()
    {
        qputenv("HOME", m_folder.path().toUtf8()); // What arrives must not end up in anyone's own folders.
        qunsetenv("CRUMPET_FAMILY_SOCKET");
        familySocket = familyUnit = m_folder.filePath(u"no family"_s); // Whoever has this device does not count.
        QVERIFY(Seal::begin());
        did.clear();
        QFile::remove(m_folder.filePath(u"phones.json"_s));
        m_phones = std::make_unique<Phones>(m_folder.filePath(u"phones.json"_s));
        m_hands = std::make_unique<Hands>();
        m_server = std::make_unique<Server>(QStringLiteral(PAGE_DIR), QStringLiteral(WORDS_DIR), m_phones.get(), m_hands.get());
        m_server->useOnly(QHostAddress(QHostAddress::LocalHost), 0);
    }
    void cleanup()
    {
        m_server.reset();
        m_phones.reset();
    }
    void nothingListensUntilThereIsAReason()
    {
        QVERIFY(m_server->address().isEmpty());
        QVERIFY(!m_server->isOffline()); // Not known yet, so nobody is told to look for the cable.
        m_server->setShowing(true);
        QVERIFY(!m_server->isOffline());
        QVERIFY(!m_server->address().isEmpty() && !m_server->link().isEmpty());
        m_server->setShowing(false);
        QVERIFY(m_server->address().isEmpty() && m_server->link().isEmpty());
        m_phones->add(u"iPhone"_s);
        QVERIFY(!m_server->address().isEmpty());
        QVERIFY(m_server->link().isEmpty());
        m_phones->forget(m_phones->list().first().toMap()[u"id"_s].toString());
        QVERIFY(m_server->address().isEmpty());
    }
    void aCodeLetsInOnePhoneOnce()
    {
        m_server->setShowing(true);
        const QByteArray code = secret();
        QSignalSpy paired(m_server.get(), &Server::paired);
        Handset phone(m_server->address(), u"code"_s, code);
        QTRY_VERIFY(phone.isIn());
        QCOMPARE(paired.size(), 1);
        QVERIFY(secret() != code);
        Handset late(m_server->address(), u"code"_s, code);
        QTRY_COMPARE(late.why, u"code"_s);
        QVERIFY(!late.isIn());

        // The next day, with what it was given.
        const QString id = phone.heard.first()[u"id"].toString();
        const QByteArray key = QByteArray::fromBase64(phone.heard.first()[u"key"].toString().toLatin1());
        m_server->setShowing(false);
        Handset again(m_server->address(), id, key);
        QTRY_VERIFY(again.isIn());
        QVERIFY(!again.heard.first().contains(u"key"_s));
        again.say({{u"t"_s, u"type"_s}, {u"erase"_s, 2}, {u"text"_s, u"é"_s}});
        QTRY_COMPARE(did, QStringList({u"erase 2"_s, u"type é"_s}));

        // Forgotten on the TV, it is out at once, and stays out.
        m_phones->add(u"another"_s);
        m_phones->forget(id);
        QTRY_COMPARE(again.why, u"unknown"_s);
        Handset back(m_server->address(), id, key);
        QTRY_COMPARE(back.why, u"unknown"_s);
    }
    void whoeverWasNotPairedCanDoNothing()
    {
        m_server->setShowing(true);
        const QString id = m_phones->add(u"iPhone"_s).id;
        Handset guess(m_server->address(), u"code"_s, Seal::secretOf(u"00000000"_s));
        Handset name(m_server->address(), id, Seal::random(32));
        Handset page(m_server->address(), u"code"_s, secret(), "http://attacker.example");
        QTRY_COMPARE(guess.why, u"code"_s);
        QTRY_COMPARE(name.why, u"unknown"_s);
        QTRY_VERIFY(page.closed);
        for (const Handset *one : {&guess, &name, &page})
            QVERIFY(one->heard.isEmpty());

        // Not even with the words themselves, without a seal.
        QWebSocket plain;
        bool closed = false;
        connect(&plain, &QWebSocket::connected, this, [&] { plain.sendBinaryMessage(R"({"t":"key","key":"ok","down":true})"); });
        connect(&plain, &QWebSocket::disconnected, this, [&] { closed = true; });
        QNetworkRequest ask(QUrl(u"ws://%1/talk"_s.arg(m_server->address())));
        ask.setRawHeader("Origin", "http://" + m_server->address().toLatin1());
        plain.open(ask);
        QTRY_VERIFY(closed);
        QCOMPARE(did, QStringList());
        QCOMPARE(m_phones->list().size(), 1);
    }
    void aCodeThatLeftTheScreenIsWorthNothing()
    {
        m_server->setShowing(true);
        const QByteArray code = secret();
        m_phones->add(u"iPhone"_s);
        m_server->setShowing(false);
        Handset phone(m_server->address(), u"code"_s, code);
        QTRY_COMPARE(phone.why, u"code"_s);
        QVERIFY(!phone.isIn());
    }
    void whatWasHeardCannotBeSentAgain()
    {
        const Phone iphone = m_phones->add(u"iPhone"_s);
        Handset phone(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(phone.isIn());
        const QByteArray ok = phone.seal(R"({"t":"type","text":"x"})");
        phone.socket.sendBinaryMessage(ok);
        phone.socket.sendBinaryMessage(ok);
        QTRY_COMPARE(phone.why, u"odd"_s);
        QCOMPARE(did, QStringList({u"type x"_s}));
        Handset next(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(next.isIn());
        next.socket.sendBinaryMessage(ok);
        QTRY_COMPARE(next.why, u"odd"_s);
        QCOMPARE(did.size(), 1);
    }
    void aHeldKeyIsLetGoWhenThePhoneFallsSilent()
    {
        const Phone iphone = m_phones->add(u"iPhone"_s);
        const QString down = u"key %1 1"_s.arg(KEY_DOWN), up = u"key %1 0"_s.arg(KEY_DOWN);
        Handset phone(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(phone.isIn());
        // The clock itself is set here, so that a busy machine cannot let go too early.
        auto *held = m_server->findChild<QTimer *>(u"held"_s);
        QVERIFY(held && held->interval() < 1000);
        held->setInterval(3600 * 1000);
        phone.say({{u"t"_s, u"key"_s}, {u"key"_s, u"down"_s}, {u"down"_s, true}});
        QTRY_COMPARE(did, QStringList({down}));
        QVERIFY(held->isActive());
        QTRY_VERIFY(held->remainingTime() < 3600 * 1000 - 20);
        const int left = held->remainingTime();
        phone.say({{u"t"_s, u"holding"_s}});
        QTRY_VERIFY(held->remainingTime() > left || (phone.say({{u"t"_s, u"holding"_s}}), false));
        QCOMPARE(did, QStringList({down}));
        held->start(0);
        QTRY_COMPARE(did, QStringList({down, up}));
        held->setInterval(3600 * 1000);
        // Or when it is gone.
        phone.say({{u"t"_s, u"key"_s}, {u"key"_s, u"down"_s}, {u"down"_s, true}});
        QTRY_COMPARE(did.size(), 3);
        phone.socket.abort();
        QTRY_COMPARE(did.size(), 4);
        // A key the remote does not have is not pressed.
        Handset other(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(other.isIn());
        other.say({{u"t"_s, u"key"_s}, {u"key"_s, u"power"_s}, {u"down"_s, true}});
        other.say({{u"t"_s, u"move"_s}, {u"x"_s, 1e300}, {u"y"_s, -3}});
        QTRY_COMPARE(did.last(), u"move 2000 -3"_s);
        QCOMPARE(did.size(), 5);
    }
    void filesArrive()
    {
        const Phone iphone = m_phones->add(u"iPhone"_s);
        QSignalSpy brought(m_server.get(), &Server::brought);
        Handset phone(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(phone.isIn());
        const QByteArray whole = Seal::random(600 * 1000);
        // At 20 kB/s a part has to arrive well within the 8 s after which the page gives up.
        QVERIFY(Visit::partSize <= 64 * 1024);
        phone.say({{u"t"_s, u"file"_s}, {u"name"_s, u"../../from-test.bin"_s}, {u"size"_s, whole.size()}});
        QTRY_COMPARE(phone.heard.last()[u"t"].toString(), u"ready"_s);
        for (qsizetype at = 0; at < whole.size(); at += Visit::partSize)
            phone.socket.sendBinaryMessage(phone.seal('\x01' + whole.sliced(at, std::min<qsizetype>(Visit::partSize, whole.size() - at))));
        QTRY_COMPARE(phone.heard.last()[u"t"].toString(), u"saved"_s);
        phone.say({{u"t"_s, u"files done"_s}});
        QTRY_COMPARE(brought.size(), 1);
        QFile file(brought.first()[2].toString());
        QCOMPARE(file.fileName(), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + u"/from-test.bin"_s);
        QVERIFY(file.open(QFile::ReadOnly));
        QCOMPARE(file.readAll(), whole);
    }
    void whatCameIsAnnouncedAlsoWhenThePhoneLeaves()
    {
        const Phone iphone = m_phones->add(u"iPhone"_s);
        QSignalSpy brought(m_server.get(), &Server::brought);
        Handset phone(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(phone.isIn());
        phone.say({{u"t"_s, u"file"_s}, {u"name"_s, u"b.bin"_s}, {u"size"_s, 0}});
        QTRY_COMPARE(phone.heard.last()[u"t"].toString(), u"saved"_s);
        phone.say({{u"t"_s, u"file"_s}, {u"name"_s, u"half.bin"_s}, {u"size"_s, 9}});
        QTRY_COMPARE(phone.heard.last()[u"t"].toString(), u"ready"_s);
        phone.socket.abort();
        QTRY_COMPARE(brought.size(), 1);
        QCOMPARE(brought.first().first().toString(), u"iPhone"_s);
        QCOMPARE(brought.first()[1].toInt(), 1);
    }
    void theTvAnswersWhenItIsAsked()
    {
        const Phone iphone = m_phones->add(u"iPhone"_s);
        Handset phone(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(phone.isIn());
        phone.say({{u"t"_s, u"there"_s}});
        QTRY_COMPARE(phone.heard.last()[u"t"].toString(), u"here"_s);
    }
    void scanningAgainReplacesTheOldPairingOnlyIfThatWorks()
    {
        const Phone old = m_phones->add(u"Phone"_s);
        m_server->setShowing(true);
        const QString file = m_folder.filePath(u"phones.json"_s);
        // A folder in its place: nothing can be written there, and root cannot either.
        QVERIFY(QFile::rename(file, file + u"-away"_s) && QDir().mkpath(file + u"/full"_s));
        Handset full(m_server->address(), u"code"_s, secret());
        full.was = old.id;
        QTRY_COMPARE(full.why, u"full"_s);
        QVERIFY(m_phones->find(old.id));
        QVERIFY(QDir(file).removeRecursively());
        Handset other(m_server->address(), old.id, old.key);
        QTRY_VERIFY(other.isIn());
        Handset phone(m_server->address(), u"code"_s, secret());
        phone.was = old.id;
        QTRY_VERIFY(phone.isIn());
        QTRY_COMPARE(other.why, u"unknown"_s);
        QVERIFY(!m_phones->find(old.id));
        QCOMPARE(m_phones->list().size(), 1);
        QCOMPARE(phone.heard.first()[u"name"].toString(), u"Phone"_s);
    }
    void noOtherPortIsTaken()
    {
        QTcpServer other;
        QVERIFY(other.listen(QHostAddress::LocalHost));
        const quint16 port = other.serverPort();
        QSignalSpy taken(m_server.get(), &Server::taken);
        // At the screen it is enough that it says so.
        m_server->useOnly(QHostAddress(QHostAddress::LocalHost), port);
        m_server->setShowing(true);
        QVERIFY(m_server->isBlocked() && m_server->address().isEmpty() && m_server->link().isEmpty());
        m_server->setShowing(false);
        QVERIFY(!m_server->isBlocked());
        QCoreApplication::processEvents();
        QCOMPARE(taken.size(), 0);
        // Once, not every time it looks.
        m_phones->add(u"iPhone"_s);
        auto *look = m_server->findChild<QTimer *>(u"look"_s);
        QVERIFY(look && look->isActive());
        look->setInterval(1);
        QSignalSpy looked(look, &QTimer::timeout);
        QTRY_VERIFY(looked.size() > 3);
        QCOMPARE(taken.size(), 1);
        QVERIFY(m_server->address().isEmpty());
        other.close();
        QTRY_VERIFY(m_server->address().endsWith(u':' + QString::number(port)));
        QVERIFY(!m_server->isBlocked());
    }
    void aFileIsHereOnlyOnceItIsOnTheDisk()
    {
        const Phone iphone = m_phones->add(u"iPhone"_s);
        Handset phone(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(phone.isIn());
        const auto send = [&](const QString &name) { phone.say({{u"t"_s, u"file"_s}, {u"name"_s, name}, {u"size"_s, 0}}); };
        const QDir folder(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
        // Only the files: that the folder waits for its names is tested in parts.cpp.
        static const auto isFolder = [](int file) { struct stat what; return ::fstat(file, &what) == 0 && S_ISDIR(what.st_mode); };
        static QSemaphore begun, first, second;
        static QAtomicInt calls;
        const auto put = qScopeGuard([] { first.release(); second.release(); syncFile = ::fsync; });
        syncFile = [](int file) { return isFolder(file) ? 0 : -1; };
        send(u"broken.bin"_s);
        QTRY_COMPARE(phone.heard.last()[u"t"].toString(), u"refused"_s);
        QVERIFY(!folder.exists(u"broken.bin"_s));

        // The disk takes its time, and the phone wants something else in the meantime.
        auto *pool = QThreadPool::globalInstance();
        pool->setMaxThreadCount(4); // also where there is one processor
        syncFile = [](int file) {
            if (isFolder(file))
                return 0;
            begun.release();
            (calls.fetchAndAddOrdered(1) ? second : first).acquire();
            return 0;
        };
        send(u"given-up.bin"_s);
        QVERIFY(QTest::qWaitFor([] { return begun.tryAcquire(); }));
        send(u"slow.bin"_s);
        QVERIFY(QTest::qWaitFor([] { return begun.tryAcquire(); }));
        first.release();
        QTRY_COMPARE(pool->activeThreadCount(), 1);
        QCoreApplication::processEvents();
        QVERIFY(folder.entryList({u"given-up*"_s, u"slow*"_s}).isEmpty());
        second.release();
        QTRY_COMPARE(phone.heard.last()[u"t"].toString(), u"saved"_s);
        QCOMPARE(phone.heard.last()[u"name"].toString(), u"slow.bin"_s);
        QVERIFY(folder.exists(u"slow.bin"_s) && !folder.exists(u"given-up.bin"_s));
    }
    void aFileThatDoesNotComeMakesRoom()
    {
        const Phone iphone = m_phones->add(u"iPhone"_s);
        static qint64 room;
        const auto put = qScopeGuard([really = Arrivals::room] { Arrivals::room = really; });
        room = Arrivals::leaveFree + 10;
        Arrivals::room = [](const QString &) { return room; };
        const QJsonObject file{{u"t"_s, u"file"_s}, {u"name"_s, u"long.bin"_s}, {u"size"_s, 8}};
        Handset before(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(before.isIn());
        before.say(file);
        QTRY_COMPARE(before.heard.last()[u"t"].toString(), u"ready"_s);
        // A second page of the same phone is refused, the first goes on.
        Handset other(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(other.isIn());
        other.say(file);
        QTRY_COMPARE(other.heard.last()[u"t"].toString(), u"refused"_s);
        QVERIFY(!before.closed);
        // The first one again, before the TV knows that it was gone.
        Handset after(m_server->address(), iphone.id, iphone.key);
        after.before = before.heard.first()[u"visit"].toString();
        QTRY_VERIFY(after.isIn());
        after.say(file);
        QTRY_COMPARE(after.heard.last()[u"t"].toString(), u"ready"_s);
        QTRY_COMPARE(before.why, u"silent"_s);
        QVERIFY(!other.closed);
        // Another phone cannot end it, even if it knew the name.
        const Phone ipad = m_phones->add(u"iPad"_s);
        Handset stranger(m_server->address(), ipad.id, ipad.key);
        stranger.before = after.heard.first()[u"visit"].toString();
        QTRY_VERIFY(stranger.isIn());

        // Only announced, and nothing comes. Parts with nothing in them do not count.
        QList<QTimer *> waits = m_server->findChildren<QTimer *>(u"waits"_s);
        waits.removeIf([](QTimer *one) { return !one->isActive(); });
        QCOMPARE(waits.size(), 1);
        QVERIFY(waits[0]->interval() <= 60000);
        waits[0]->start(3600 * 1000);
        QTRY_VERIFY(waits[0]->remainingTime() < 3600 * 1000 - 50);
        after.heard.clear();
        after.socket.sendBinaryMessage(after.seal("\x01"));
        after.say({{u"t"_s, u"there"_s}});
        QTRY_COMPARE(after.heard.size(), 1);
        QVERIFY(waits[0]->remainingTime() < 3600 * 1000 - 50);
        QVERIFY(!after.closed);
        waits[0]->start(0);
        QTRY_COMPARE(after.why, u"silent"_s);
    }
    void whateverAPhoneSaysIsASignOfLife()
    {
        const Phone iphone = m_phones->add(u"iPhone"_s);
        Handset phone(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(phone.isIn());
        // Its pong is stuck behind a long file.
        auto *socket = m_server->findChild<QWebSocket *>();
        QVERIFY(socket && socket->disconnect(SIGNAL(pong(quint64,QByteArray))));
        auto *pulse = m_server->findChild<QTimer *>(u"pulse"_s);
        QVERIFY(pulse->isActive() && pulse->interval() <= 15000);
        QSignalSpy beats(pulse, &QTimer::timeout);
        const auto talk = connect(&phone.socket, &QWebSocket::binaryMessageReceived, this, [&] { phone.say({{u"t"_s, u"there"_s}}); });
        phone.say({{u"t"_s, u"there"_s}});
        pulse->setInterval(200);
        QTRY_VERIFY(beats.size() >= 4 || phone.closed);
        QVERIFY(!phone.closed);
        disconnect(talk);
        QTRY_COMPARE(phone.why, u"silent"_s);
    }
    void theTvStopsWhileSomeoneOnlyKnocked()
    {
        m_server->setShowing(true);
        QTcpSocket socket;
        const QString address = m_server->address();
        socket.connectToHost(address.section(u':', 0, 0), address.section(u':', 1).toUShort());
        QTRY_COMPARE(m_server->knocking(), 1);
        m_server.reset(); // Seen by the address checker that this is built with.
        QTRY_COMPARE(socket.state(), QAbstractSocket::UnconnectedState);
    }

    void whoeverDoesNotListenIsLetGo_data()
    {
        QTest::addColumn<bool>("in");
        QTest::newRow("a stranger") << false;
        QTest::newRow("a phone that is in") << true;
    }
    void whoeverDoesNotListenIsLetGo()
    {
        QFETCH(bool, in);
        m_server->setShowing(true);
        const QString address = m_server->address();
        std::unique_ptr<Handset> phone;
        QTcpSocket raw;
        if (in) {
            phone = std::make_unique<Handset>(address, u"code"_s, secret());
            QTRY_VERIFY(phone->isIn());
        } else {
            raw.connectToHost(address.section(u':', 0, 0), address.section(u':', 1).toUShort());
            raw.write("GET /talk HTTP/1.1\r\nHost: " + address.toLatin1() + "\r\nOrigin: http://" + address.toLatin1()
                + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: MDEyMzQ1Njc4OWFiY2RlZg==\r\n\r\n");
        }
        QTRY_VERIFY(m_server->findChild<QWebSocket *>());
        QPointer<QWebSocket> there = m_server->findChild<QWebSocket *>();
        // Any answer that is written and not taken: the timer looks at nothing else.
        qint64 most = 0;
        QTcpSocket *line = in ? phone->socket.findChild<QTcpSocket *>() : &raw;
        QVERIFY(line);
        // It reads nothing any more. With half a message in hand it would hang up by itself after 5 s.
        disconnect(line, &QIODevice::readyRead, nullptr, nullptr);
        line->setReadBufferSize(1);
        const QByteArray one = QByteArray::fromHex("89fd00000000") + QByteArray(125, 'x');
        QByteArray many;
        for (int i = 0; i < 8000; ++i)
            many += one;
        QElapsedTimer time;
        time.start();
        while (there && time.elapsed() < 6000) {
            if (line->bytesToWrite() < 4 * many.size() && line->state() == QAbstractSocket::ConnectedState)
                line->write(many);
            QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
            if (there)
                most = std::max(most, there->bytesToWrite());
        }
        qInfo("%lld bytes waited at the most, gone after %lld ms", most, time.elapsed());
        QVERIFY(!there && most < 200'000'000);
    }

    void onlyWhatThePhoneSentIsShown()
    {
        const Phone iphone = m_phones->add(u"iPhone"_s);
        QSignalSpy show(m_server.get(), &Server::show);
        m_server->useViewer(u"/usr/bin/true"_s);
        Handset phone(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(phone.isIn());
        for (const auto &[name, may] : {std::pair{u"a.jpg"_s, true}, {u"a.sh"_s, false}}) {
            phone.heard.clear();
            phone.say({{u"t"_s, u"file"_s}, {u"name"_s, name}, {u"size"_s, 0}});
            QTRY_COMPARE(phone.heard.size(), 2);
            QCOMPARE(phone.heard.last().contains(u"show"_s), may);
        }
        for (const QJsonValue &which : {QJsonValue(1), QJsonValue(-1), QJsonValue(u"/etc/passwd"_s), QJsonValue(0)})
            phone.say({{u"t"_s, u"show"_s}, {u"which"_s, which}});
        QTRY_COMPARE(show.size(), 1);
        QVERIFY(show.first().first().toString().endsWith(u"/From phones/a.jpg"_s));
    }
    void webAddressesAreOpenedForAPairedPhone()
    {
        const Phone iphone = m_phones->add(u"iPhone"_s);
        QSignalSpy open(m_server.get(), &Server::open);
        const auto ask = [](Handset &phone, const QString &link) {
            phone.heard.clear();
            phone.say({{u"t"_s, u"open"_s}, {u"link"_s, link}});
            phone.say({{u"t"_s, u"there"_s}}); // Its answer comes after that of the first.
        };
        {
            Handset without(m_server->address(), iphone.id, iphone.key);
            QTRY_VERIFY(without.isIn());
            QVERIFY(!without.heard.first()[u"opens"].toBool());
            ask(without, u"https://example.org/"_s);
            QTRY_COMPARE(without.heard.size(), 1);
            QCOMPARE(open.size(), 0);
        }
        m_server->useBrowser(true);
        Handset phone(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(phone.isIn());
        QVERIFY(phone.heard.first()[u"opens"].toBool());
        // However slow the machine is, no second goes by until the test says so.
        const auto timers = m_server->findChildren<QTimer *>(u"opened"_s);
        QVERIFY(!timers.isEmpty());
        for (QTimer *one : timers) {
            QCOMPARE(one->interval(), 1000);
            one->setInterval(3600 * 1000);
        }
        ask(phone, u"file:///etc/passwd"_s);
        QTRY_COMPARE(phone.heard.size(), 2);
        QVERIFY(phone.heard.first()[u"t"] == u"opened"_s && !phone.heard.first()[u"ok"].toBool());
        QCOMPARE(open.size(), 0);
        ask(phone, u"https://example.org/a?b=c"_s);
        QTRY_COMPARE(phone.heard.size(), 2);
        QVERIFY(phone.heard.first()[u"ok"].toBool());
        QCOMPARE(open.size(), 1);
        QCOMPARE(open.first().first().toString(), u"https://example.org/a?b=c"_s);
        // Not one after the other as fast as it can: the last one, a little later.
        for (const QString &link : {u"https://example.org/b"_s, u"https://example.org/c"_s}) {
            ask(phone, link);
            QTRY_COMPARE(phone.heard.size(), 1); // only the sign of life is answered yet
            QCOMPARE(phone.heard.first()[u"t"].toString(), u"here"_s);
        }
        QCOMPARE(open.size(), 1);
        for (QTimer *one : timers)
            if (one->isActive())
                one->start(0);
        QTRY_COMPARE(open.size(), 2);
        QCOMPARE(open.last().first().toString(), u"https://example.org/c"_s);
    }
    void nothingIsOpenedWhileAChildHasTheTv_data()
    {
        QTest::addColumn<QByteArray>("answer");
        QTest::addColumn<bool>("opens");
        QTest::newRow("a grown-up") << QByteArray("{\"who\": \"grown\"}\n") << true;
        QTest::newRow("a child") << QByteArray("{\"who\": \"lily\"}\n") << false;
        QTest::newRow("nobody yet") << QByteArray("{\"who\": null}\n") << false;
        QTest::newRow("nonsense") << QByteArray("?\n") << false;
        QTest::newRow("it hangs up") << QByteArray() << false;
        QTest::newRow("in two parts") << QByteArray("{\"who\": |\"grown\"}\n") << true;
        QTest::newRow("silence") << QByteArray("silence") << false;
        QTest::newRow("it does not run") << QByteArray("gone") << false;
    }
    void nothingIsOpenedWhileAChildHasTheTv()
    {
        QFETCH(QByteArray, answer);
        QFETCH(bool, opens);
        QTemporaryDir folder;
        QLocalServer family;
        QVERIFY(family.listen(folder.filePath(u"family"_s)));
        connect(&family, &QLocalServer::newConnection, this, [&] {
            QLocalSocket *asks = family.nextPendingConnection();
            connect(asks, &QLocalSocket::readyRead, asks, [asks, answer] {
                if (answer == "silence")
                    return;
                const QList<QByteArray> parts = answer.split('|');
                asks->write(parts.first());
                asks->flush();
                QTimer::singleShot(parts.size() > 1 ? 100 : 0, asks, [asks, parts] {
                    if (parts.size() > 1)
                        asks->write(parts.last());
                    asks->disconnectFromServer();
                });
            });
        });
        const auto after = qScopeGuard([socket = familySocket, unit = familyUnit, patience = familyPatience] {
            familySocket = socket;
            familyUnit = unit;
            familyPatience = patience;
        });
        familyUnit = folder.path(); // there
        familySocket = family.fullServerName();
        if (answer == "gone")
            family.close();
        if (answer == "silence")
            familyPatience = 200;
        QSignalSpy open(m_server.get(), &Server::open), show(m_server.get(), &Server::show);
        m_server->useBrowser(true);
        m_server->useViewer(u"/usr/bin/true"_s);
        const Phone iphone = m_phones->add(u"iPhone"_s);
        Handset phone(m_server->address(), iphone.id, iphone.key);
        QTRY_VERIFY(phone.isIn());
        phone.say({{u"t"_s, u"file"_s}, {u"name"_s, u"a.jpg"_s}, {u"size"_s, 0}});
        QTRY_COMPARE(phone.heard.last()[u"t"].toString(), u"saved"_s);
        for (const QJsonObject &what : {QJsonObject{{u"t"_s, u"open"_s}, {u"link"_s, u"https://example.org/"_s}}, QJsonObject{{u"t"_s, u"show"_s}, {u"which"_s, 0}}}) {
            phone.heard.clear();
            phone.say(what);
            QTRY_COMPARE(phone.heard.size(), 1);
            QCOMPARE(phone.heard.first()[u"ok"].toBool(), opens);
            QCOMPARE(phone.heard.first()[u"why"].toString(), opens ? QString() : u"child"_s);
        }
        QCOMPARE(open.size(), int(opens));
        QCOMPARE(show.size(), int(opens));
    }
    void whatElseABrowserMayAsk()
    {
        m_server->setShowing(true);
        const QByteArray host = "\r\nHost: " + m_server->address().toLatin1() + "\r\n\r\n";
        QVERIFY(ask("GET / HTTP/1.1" + host).startsWith("HTTP/1.1 200 "));
        QVERIFY(ask("GET /remote.js HTTP/1.1" + host).contains("secretbox"));
        QVERIFY(ask("GET /words/es.json HTTP/1.1" + host).contains("mando"));
        QVERIFY(ask("GET /../src/seal.cpp HTTP/1.1" + host).startsWith("HTTP/1.1 404 "));
        QVERIFY(ask("POST / HTTP/1.1" + host).startsWith("HTTP/1.1 405 "));
        QVERIFY(ask("GET / HTTP/1.1\r\nHost: tv.attacker.example\r\n\r\n").startsWith("HTTP/1.1 403 "));
        QVERIFY(ask("nonsense\r\n\r\n").startsWith("HTTP/1.1 400 "));
        // The page itself gives nothing away.
        QVERIFY(!ask("GET / HTTP/1.1" + host).contains(decide::readCode(m_server->shownCode()).toLatin1()));
    }
};
QTEST_GUILESS_MAIN(TalkTest)
#include "talk.moc"
