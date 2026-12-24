// The server with phones that are paired, phones that are not, and pages from elsewhere. What
// would be pressed is only written down here.
#include "../src/hands.h"
#include "../src/phones.h"
#include "../src/seal.h"
#include "../src/server.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QWebSocket>
#include <QtEndian>
#include <linux/input-event-codes.h>
#include <sodium.h>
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
    QString why;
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
            say({{u"t"_s, u"hello"_s}});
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
        QVERIFY(Seal::begin());
        did.clear();
        QFile::remove(m_folder.filePath(u"phones.json"_s));
        m_phones = std::make_unique<Phones>(m_folder.filePath(u"phones.json"_s));
        m_hands = std::make_unique<Hands>();
        m_server = std::make_unique<Server>(QStringLiteral(PAGE_DIR), QStringLiteral(WORDS_DIR), m_phones.get(), m_hands.get());
        m_server->useOnly(QHostAddress(QHostAddress::LocalHost));
    }
    void cleanup()
    {
        m_server.reset();
        m_phones.reset();
    }
    void nothingListensUntilThereIsAReason()
    {
        QVERIFY(m_server->address().isEmpty());
        m_server->setShowing(true);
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
        phone.say({{u"t"_s, u"key"_s}, {u"key"_s, u"down"_s}, {u"down"_s, true}});
        for (int i = 0; i < 5; ++i) {
            QTest::qWait(250);
            phone.say({{u"t"_s, u"holding"_s}});
        }
        QCOMPARE(did, QStringList({down}));
        QTRY_COMPARE_WITH_TIMEOUT(did, QStringList({down, up}), 1500);
        // Or when it is gone.
        phone.say({{u"t"_s, u"key"_s}, {u"key"_s, u"down"_s}, {u"down"_s, true}});
        QTRY_COMPARE(did.size(), 3);
        phone.socket.abort();
        QTRY_COMPARE_WITH_TIMEOUT(did.size(), 4, 500);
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
        phone.say({{u"t"_s, u"file"_s}, {u"name"_s, u"../../from-test.bin"_s}, {u"size"_s, whole.size()}});
        QTRY_COMPARE(phone.heard.last()[u"t"].toString(), u"ready"_s);
        for (qsizetype at = 0; at < whole.size(); at += 256 * 1024)
            phone.socket.sendBinaryMessage(phone.seal('\x01' + whole.sliced(at, std::min<qsizetype>(256 * 1024, whole.size() - at))));
        QTRY_COMPARE(phone.heard.last()[u"t"].toString(), u"saved"_s);
        phone.say({{u"t"_s, u"files done"_s}});
        QTRY_COMPARE(brought.size(), 1);
        QFile file(brought.first()[2].toString());
        QCOMPARE(file.fileName(), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + u"/from-test.bin"_s);
        QVERIFY(file.open(QFile::ReadOnly));
        QCOMPARE(file.readAll(), whole);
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
