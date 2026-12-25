#include "../src/arrivals.h"
#include "../src/decide.h"
#include "../src/disk.h"
#include "../src/phones.h"
#include "../src/seal.h"
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <csignal>
#include <linux/input-event-codes.h>
#include <sys/resource.h>
using namespace decide;
using namespace Qt::StringLiterals;

class PartsTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_folder;
    const QList<Net> nets = {{QHostAddress(u"100.64.3.9"_s), 24}, {QHostAddress(u"192.168.1.20"_s), 24}};
private Q_SLOTS:
    void initTestCase()
    {
        qputenv("HOME", m_folder.path().toUtf8()); // What arrives must not end up in anyone's own folders.
        QVERIFY(Seal::begin());
    }
    void aCodeCanBeTypedAsPeopleDo()
    {
        const QString code = newCode();
        QCOMPARE(readCode(code), code);
        QCOMPARE(readCode(showCode(code).toLower()), code);
        QVERIFY(newCode() != code);
        QCOMPARE(readCode(u" kio-1l 23 45 "_s), QString()); // nine
        QCOMPARE(readCode(u"k1o1-l234"_s), u"K1011234"_s);
        QCOMPARE(readCode(u"K7QM-3XP"_s), QString());
        QCOMPARE(readCode(u"K7QM-3XP!"_s), QString());
        QCOMPARE(showCode({}), QString());
    }
    void onlyOurOwnNetworksAreNear()
    {
        const auto near = [&](const QString &who) { return isNear(QHostAddress(who), nets); };
        QVERIFY(near(u"192.168.1.77"_s));
        QVERIFY(near(u"::ffff:192.168.1.77"_s));
        QVERIFY(!near(u"192.168.2.77"_s));
        QVERIFY(!near(u"203.0.113.5"_s));
        QVERIFY(!near(u"fe80::1"_s));
        QVERIFY(!near(u"127.0.0.1"_s));
        QVERIFY(!isNear(QHostAddress(u"203.0.113.5"_s), {{QHostAddress(u"10.0.0.2"_s), 0}}));
        QCOMPARE(best(nets), QHostAddress(u"192.168.1.20"_s));
        QVERIFY(best({}).isNull());
    }
    void thisDeviceIsNoPhone()
    {
        const QList<QHostAddress> ours = {QHostAddress(u"192.168.1.20"_s), QHostAddress(u"192.168.1.21"_s)};
        QVERIFY(isOwn(QHostAddress(u"::ffff:192.168.1.21"_s), ours));
        QVERIFY(isOwn(QHostAddress(u"127.0.0.1"_s), ours));
        QVERIFY(!isOwn(QHostAddress(u"192.168.1.77"_s), ours));
    }
    void anotherNameForThisDeviceIsNotOurs()
    {
        QVERIFY(isOurs("192.168.1.20:2468", nets, 2468));
        QVERIFY(!isOurs("192.168.1.20:80", nets, 2468));
        QVERIFY(!isOurs("192.168.1.20", nets, 2468));
        QVERIFY(!isOurs("tv.attacker.example:2468", nets, 2468));
        QVERIFY(!isOurs("", nets, 2468));
    }
    void keysAreOnlyThoseOfTheRemote()
    {
        QCOMPARE(keyFor(u"home"_s), KEY_HOMEPAGE);
        QCOMPARE(keyFor(u"power"_s), 0);
        QCOMPARE(keyFor({}), 0);
    }
    void whatABrowserAsks()
    {
        bool bad;
        auto ask = readAsk("GET /talk?x=1 HTTP/1.1\r\nHost: 192.168.1.20:2468\r\nOrigin: http://x\r\nUpgrade: WebSocket\r\n\r\nrest", &bad);
        QVERIFY(ask && !bad);
        QCOMPARE(ask->path, "/talk");
        QCOMPARE(ask->host, "192.168.1.20:2468");
        QCOMPARE(ask->origin, "http://x");
        QVERIFY(ask->socket);
        ask = readAsk("GET /remote.js HTTP/1.1\r\nHost: a\r\n\r\n", &bad);
        QVERIFY(ask && !ask->socket);
        QCOMPARE(ask->path, "/remote.js");
        QVERIFY(!readAsk("GET / HTTP/1.1\r\nHost: a", &bad) && !bad);
        for (const QByteArray &odd : {QByteArray("\r\n\r\n"), QByteArray("GET /\r\n\r\n"), QByteArray("GET http://a/ HTTP/1.1\r\nHost: a\r\n\r\n"), QByteArray("GET / HTTP/1.1\r\n\r\n"),
                                      QByteArray("GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n"), QByteArray("GET / HTTP/1.1\r\nnothing\r\n\r\n"), QByteArray(9000, 'a')})
            QVERIFY2(!readAsk(odd, &bad) && bad, odd.left(60));
    }
    void aNameCannotLeaveItsFolder()
    {
        QCOMPARE(safeName(u"IMG_0001.JPG"_s), u"IMG_0001.JPG"_s);
        QCOMPARE(safeName(u"../../.config/autostart/x.desktop"_s), u"x.desktop"_s);
        QCOMPARE(safeName(u"C:\\photos\\a.png"_s), u"a.png"_s);
        QCOMPARE(safeName(u"..."_s), u"file"_s);
        QCOMPARE(safeName(u""_s), u"file"_s);
        QCOMPARE(safeName(u".hidden"_s), u"hidden"_s);
        QCOMPARE(safeName(u"a\nb\0c.txt"_s), u"abc.txt"_s);
        QCOMPARE(safeName(u"photo\u202Egpj.exe"_s), u"photogpj.exe"_s);
        QCOMPARE(safeName(u"Été à la mer 🏖.jpg"_s), u"Été à la mer 🏖.jpg"_s);
        const QString longest = safeName(QString(u"🏖"_s).repeated(200) + u".jpg"_s);
        QVERIFY(longest.toUtf8().size() <= 200 && longest.endsWith(u".jpg"_s) && !longest.contains(QChar::ReplacementCharacter));
        QCOMPARE(QString::fromUtf8(longest.toUtf8()), longest);
        QCOMPARE(another(u"a.tar.gz"_s, 1), u"a.tar.gz"_s);
        QCOMPARE(another(u"Photo.jpg"_s, 2), u"Photo (2).jpg"_s);
        QCOMPARE(another(u"notes"_s, 3), u"notes (3)"_s);
        QCOMPARE(shelfFor(u"a.HEIC"_s), Shelf::Pictures);
        QCOMPARE(shelfFor(u"a.mov"_s), Shelf::Videos);
        QCOMPARE(shelfFor(u"jpg"_s), Shelf::Downloads);
        QCOMPARE(phoneKind(u"Mozilla/5.0 (iPhone; CPU iPhone OS 20_0 like Mac OS X)"_s), u"iPhone"_s);
        QCOMPARE(phoneKind(u"Mozilla/5.0 (Linux; Android 16; K)"_s), u"Android phone"_s);
        QCOMPARE(phoneKind({}), u"Phone"_s);
    }
    void aSealWithoutTheSecretStaysShut()
    {
        const QByteArray secret = Seal::secretOf(u"K7QM3XPA"_s);
        QVERIFY(!Seal(secret, "short").isValid());
        QVERIFY(!Seal("short", QByteArray(32, 9)).isValid());
        // With this key, what comes out would be the same for everyone.
        QVERIFY(!Seal(secret, QByteArray(32, 0)).isValid());
        Seal seal(secret, Seal::random(32));
        QVERIFY(seal.isValid());
        QCOMPARE(seal.ours().size(), 32);
        QVERIFY(!seal.open({}));
        QVERIFY(!seal.open(QByteArray(40, 'x')));
        // The same words are never sealed the same way twice, and not even we take back our own.
        const QByteArray once = seal.close("up");
        QVERIFY(once != seal.close("up"));
        QVERIFY(!seal.open(once));
    }
    void phonesAreKept()
    {
        QTemporaryDir folder;
        const QString file = folder.filePath(u"new/phones.json"_s);
        Phones phones(file);
        const Phone one = phones.add(u"iPhone"_s), two = phones.add(u"iPhone"_s);
        QCOMPARE(two.name, u"iPhone (2)"_s);
        QVERIFY(one.key.size() == 32 && one.key != two.key && one.id != two.id);
        QCOMPARE(QFile::permissions(file) & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
        QVERIFY(!phones.list().first().toMap().contains(u"key"_s));
        Phones again(file);
        QCOMPARE(again.find(two.id)->key, two.key);
        QVERIFY(!again.find(u"code"_s) && !again.find({}));
        // A name is there after a power cut only once its folder was written too.
        syncFile = [](int) { return -1; };
        const bool added = !again.add(u"iPhone"_s).id.isEmpty();
        again.forget(one.id);
        const bool unsaved = again.isUnsaved();
        syncFile = ::fsync;
        QVERIFY(!added && unsaved);
        again.saw(two.id);
        QVERIFY(!again.isUnsaved());
        syncFile = [](int) { return -1; };
        again.forget(two.id);
        const bool last = again.isUnsaved();
        syncFile = ::fsync;
        QVERIFY(last);
        QVERIFY(!QFile::exists(file));
    }
    void aForgottenPhoneStaysOutWhenNothingCanBeWritten()
    {
        // As on a full disk: files can be made and taken away, but nothing can be written into them.
        QTemporaryDir folder;
        const QString file = folder.filePath(u"phones.json"_s);
        Phones phones(file);
        const Phone lost = phones.add(u"iPhone"_s), kept = phones.add(u"iPad"_s);
        rlimit before;
        QCOMPARE(getrlimit(RLIMIT_FSIZE, &before), 0);
        const rlimit none{0, before.rlim_max};
        signal(SIGXFSZ, SIG_IGN);
        QCOMPARE(setrlimit(RLIMIT_FSIZE, &none), 0);
        QVERIFY(phones.add(u"Phone"_s, kept.id).id.isEmpty());
        QVERIFY(phones.find(kept.id) && !phones.isUnsaved());
        phones.forget(lost.id);
        const bool unsaved = phones.isUnsaved();
        const Phones started(file);
        QCOMPARE(setrlimit(RLIMIT_FSIZE, &before), 0);
        QVERIFY(unsaved);
        QVERIFY(!started.find(lost.id));
        // With room again everything is written down, without anyone asking.
        auto *again = phones.findChild<QTimer *>(u"again"_s);
        QVERIFY(again->interval() <= 60000);
        again->start(0);
        QTRY_VERIFY(!phones.isUnsaved());
        QVERIFY(Phones(file).find(kept.id));
    }
    void phonesTogetherLeaveRoom()
    {
        static qint64 room;
        const auto really = std::exchange(Arrivals::room, [](const QString &) { return room; });
        room = Arrivals::leaveFree + 10;
        Arrivals one, other;
        QCOMPARE(one.begin(u"one"_s, 6), QString());
        QVERIFY(!other.begin(u"other"_s, 6).isEmpty());
        QCOMPARE(other.begin(u"other"_s, 4), QString());
        // What was sent is not counted twice, and what will not come not at all.
        QCOMPARE(one.take("abc"), QString());
        room -= 3;
        other.drop();
        QCOMPARE(other.begin(u"other"_s, 4), QString());
        // An app that is added meanwhile takes the rest.
        room = Arrivals::leaveFree + 2;
        const QString why = one.take("def");
        Arrivals::room = really;
        QVERIFY(!why.isEmpty() && !one.isComing());
    }
    void filesArePutAwayAndNeverReplaced()
    {
        Arrivals files;
        for (const QString &want : {u"a.bin"_s, u"a (2).bin"_s}) {
            QCOMPARE(files.begin(u"../a.bin"_s, 4), QString());
            QCOMPARE(files.take("ab"), QString());
            QVERIFY(!files.isWhole());
            QCOMPARE(files.take("cd"), QString());
            QVERIFY(files.isWhole());
            QCOMPARE(files.keep(), QString());
            QCOMPARE(QFileInfo(files.place()).fileName(), want);
            QCOMPARE(QFileInfo(files.place()).path(), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
            QVERIFY(!QFileInfo(files.place()).isExecutable());
        }
        // The name has to be on the disk as well.
        QCOMPARE(files.begin(u"b.bin"_s, 0), QString());
        syncFile = [](int) { return -1; };
        const QString why = files.keep();
        syncFile = ::fsync;
        QVERIFY(!why.isEmpty() && !QFile::exists(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + u"/b.bin"_s));
        QVERIFY(!files.begin(u"a.bin"_s, -1).isEmpty());
        QVERIFY(!files.begin(u"a.bin"_s, 1LL << 60).isEmpty());
        QCOMPARE(files.begin(u"a.bin"_s, 1), QString());
        QVERIFY(!files.take("more than it said").isEmpty());
        QVERIFY(!files.isComing());
        files.begin(u"a.bin"_s, 9);
        files.drop();
        files.begin(u"a.bin"_s, 9);
        Arrivals::tidy();
        const QDir folder(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
        QCOMPARE(folder.entryList(QDir::Files | QDir::Hidden).filter(u".part"_s), QStringList());
    }
    void onlyWebAddressesAreOpened()
    {
        using decide::webLink;
        QCOMPARE(webLink(u" https://example.org/a b?c=d#e "_s), QString());
        QCOMPARE(webLink(u" https://example.org/a%20b?c=$HOME#e\n"_s), u"https://example.org/a%20b?c=$HOME#e"_s);
        QCOMPARE(webLink(u"https://example.org/?a=%7C&b=100%25n&c=[1]"_s), u"https://example.org/?a=%7C&b=100%25n&c=[1]"_s);
        QCOMPARE(webLink(u"HTTP://192.0.2.4:8080"_s), u"http://192.0.2.4:8080"_s);
        QCOMPARE(webLink(u"https://münchen.example/ü"_s), u"https://xn--mnchen-3ya.example/%C3%BC"_s);
        for (const QString &bad : {u""_s, u"example.org"_s, u"--url=https://example.org"_s, u"file:///etc/passwd"_s, u"javascript:alert(1)"_s, u"data:text/html,x"_s, u"view-source:https://example.org"_s,
                                   u"ftp://example.org/"_s, u"https://"_s, u"https:///etc"_s, u"https://bank.example@evil.example/"_s, u"https://a:b@evil.example/"_s, u"https://example.org/"_s + QString(8000, u'a')})
            QVERIFY2(webLink(bad).isEmpty(), qPrintable(bad));
    }
    // A text without a translation shows up in English in the middle of another language.
    void everyLanguageHasEveryText()
    {
        // Where texts are, and how one is written there.
        QStringList texts;
        const auto gather = [&](const QString &path, const char *how) {
            QFile file(here(path));
            QVERIFY2(file.open(QFile::ReadOnly), qPrintable(path));
            const int before = texts.size();
            for (auto found = QRegularExpression(QLatin1String(how)).globalMatch(QString::fromUtf8(file.readAll())); found.hasNext();)
                if (const QString text = found.next().captured(1).trimmed(); text.contains(QRegularExpression(u"[a-z]{2}|TV|OK"_s)))
                    texts << text;
            QVERIFY2(texts.size() > before, qPrintable(path));
        };
        gather(u"ui/Main.qml"_s, "qsTr\\(\"([^\"]+)\"\\)");
        gather(u"src/main.cpp"_s, "\\btr\\(\"([^\"]+)\"\\)");
        gather(u"src/decide.cpp"_s, "\\btr\\(\"([^\"]+)\"\\)");
        gather(u"src/arrivals.cpp"_s, "\\bsay\\(\"([^\"]+)\"\\)");
        gather(u"page/remote.js"_s, "\\bw\\('([^']+)'");
        gather(u"page/index.html"_s, "aria-label=\"([^\"]+)\"");
        // Between the marks of the page, but not its comments or what shows only without a script.
        gather(u"page/index.html"_s, "(?<!--)(?<!<noscript)>([^<>]+)<");
        const QStringList files = QDir(here(u"words"_s)).entryList({u"*.json"_s});
        QCOMPARE(files.size(), 11); // English needs none.
        QFile entry(here(u"session/io.github.oncrumpet.remote.desktop"_s));
        QVERIFY(entry.open(QFile::ReadOnly));
        const QString tile = QString::fromUtf8(entry.readAll());
        for (const QString &name : files) {
            QFile file(here(u"words/"_s + name));
            QVERIFY(file.open(QFile::ReadOnly));
            const QJsonObject words = QJsonDocument::fromJson(file.readAll()).object();
            for (const QString &text : std::as_const(texts)) {
                const QString said = words[text].toString();
                QVERIFY2(!said.isEmpty(), qPrintable(name + u" lacks: "_s + text));
                for (const QString &place : {u"%1"_s, u"%2"_s})
                    QVERIFY2(said.contains(place) == text.contains(place), qPrintable(name + u" loses "_s + place + u" in: "_s + text));
            }
            // The page sends people to this tile by its name.
            const QString id = name.chopped(5);
            QVERIFY2(tile.contains(u"\nName[%1]=%2\n"_s.arg(id, words[u"Phone as remote"].toString())), qPrintable(name));
            QVERIFY2(tile.contains(u"\nComment[%1]="_s.arg(id)), qPrintable(name));
        }
    }

private:
    static QString here(const QString &path) { return QStringLiteral(HERE) + u'/' + path; }
};
QTEST_GUILESS_MAIN(PartsTest)
#include "parts.moc"
