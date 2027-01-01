// The list of podcasts, a podcast's own feed, and how far somebody listened.
#include "../src/kept.h"
#include "../src/marks.h"
#include "../src/podcasts.h"
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <zlib.h>

using namespace Qt::StringLiterals;
using namespace shows;

static QByteArray packed(const QByteArray &text)
{
    z_stream stream{};
    deflateInit2(&stream, 6, Z_DEFLATED, 16 + MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
    QByteArray out(qsizetype(deflateBound(&stream, text.size())) + 100, 0);
    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(text.constData()));
    stream.avail_in = uInt(text.size());
    stream.next_out = reinterpret_cast<Bytef *>(out.data());
    stream.avail_out = uInt(out.size());
    deflate(&stream, Z_FINISH);
    out.truncate(qsizetype(stream.total_out));
    deflateEnd(&stream);
    return out;
}

// number, standing, language, flags, kinds, name, makers, feed, picture, about
static const QByteArray list = "crumpet podcasts 1 2026-12-28\n"
    "1\t90\ten\t\tns\tHarbour Morning\tPier Radio\thttps://feeds.example.com/harbour\thttps://img.example.com/h.jpg\tWhat is new at the pier\n"
    "2\t80\ten\te\tc\tRude Seagulls\tPier Radio\thttps://feeds.example.com/rude\t\t\n"
    "3\t70\tfr\t\th\tLes Étoiles d'été\tStudio Lune\thttp://feeds.example.com/etoiles\t\t\n"
    "4\t60\ten-GB\t\tn\tThe Harbour\tOld Town\thttps://feeds.example.com/old\t\t\n"
    "5\t50\ten\t\tn\tAt home\tNobody\thttps://192.168.1.1/feed\thttps://192.168.1.1/x.jpg\t\n"
    "6\tbroken\n"
    "7\t40\tde\t\tg\tBrettspiele\tHafen\thttps://feeds.example.com/brett\t\t\n";

static QStringList names(const List &all, const QList<int> &which)
{
    QStringList out;
    for (const int i : which)
        out << all.at(i).name;
    return out;
}

static QByteArray item(const QByteArray &number, const QByteArray &name, const QByteArray &more = {}, const QByteArray &address = {})
{
    return "<item><title>" + name + "</title><guid>" + number + "</guid><enclosure type=\"audio/mpeg\" url=\"" + (address.isEmpty() ? "https://sound.example.com/" + number + ".mp3" : address) + "\"/>" + more + "</item>";
}
static QByteArray feed(const QByteArray &inside, const QByteArray &about = {})
{
    return "<?xml version=\"1.0\"?><rss xmlns:itunes=\"x\"><channel><title>Harbour Morning</title><itunes:author>Pier Radio</itunes:author>" + about + inside + "</channel></rss>";
}

/// Answers what is asked as /at/ADDRESS.
class Server : public QTcpServer
{
public:
    QHash<QString, QByteArray> answers;
    QStringList asked;
    Server()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            auto *line = nextPendingConnection();
            connect(line, &QTcpSocket::readyRead, line, [this, line] {
                const QByteArray words = line->readAll();
                const QString address = QUrl::fromPercentEncoding(words.split(' ').value(1).sliced(4));
                asked << address;
                const QByteArray answer = answers.value(address);
                line->write((answer.isEmpty() ? "HTTP/1.1 404 No\r\n" : "HTTP/1.1 200 OK\r\n") + "Connection: close\r\nContent-Length: "_ba + QByteArray::number(answer.size()) + "\r\n\r\n" + answer);
                line->disconnectFromHost();
            });
        });
    }
    Way way() const { return [at = u"http://127.0.0.1:%1/at/"_s.arg(serverPort())](const QString &address) { return at + QString::fromLatin1(QUrl::toPercentEncoding(address)); }; }
};

class ShowsTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void theListIsRead()
    {
        const List all = List::read(packed(list));
        QCOMPARE(all.size(), 6);
        const Show one = all.at(0);
        QCOMPARE(one.name, u"Harbour Morning"_s);
        QCOMPARE(one.by, u"Pier Radio"_s);
        QCOMPARE(one.about, u"What is new at the pier"_s);
        QCOMPARE(one.cover, u"https://img.example.com/h.jpg"_s);
        QCOMPARE(all.at(2).feed, u"https://feeds.example.com/etoiles"_s);
        QVERIFY(all.isOf(2, u"https://feeds.example.com/etoiles"_s));
        QVERIFY(!all.isOf(0, u"https://feeds.example.com/etoiles"_s));
        // Nothing leads home.
        QCOMPARE(all.at(4).feed, QString());
        QCOMPARE(all.at(4).cover, QString());
        QCOMPARE(all.languages(), (QStringList{u"en"_s, u"de"_s, u"fr"_s}));
        // Not a list, not whole, or of another form
        QCOMPARE(List::read("crumpet podcasts 1 x\n").size(), 0);
        QCOMPARE(List::read(packed(list).chopped(20)).size(), 0);
        QCOMPARE(List::read(packed("crumpet podcasts 2"_ba + list.sliced(18))).size(), 0);
    }
    void showsAreFound()
    {
        const List all = List::read(packed(list));
        QCOMPARE(names(all, all.of(u"n"_s, u"en"_s, true)), (QStringList{u"Harbour Morning"_s, u"The Harbour"_s, u"At home"_s}));
        QCOMPARE(all.of({}, u"en"_s, true).size(), 4);
        QCOMPARE(all.of({}, u"en"_s, false).size(), 3);
        QCOMPARE(all.of({}, {}, true).size(), 6);
        // The very name first, also without "the".
        QCOMPARE(names(all, all.named(u"harbour"_s, u"en"_s, true)), (QStringList{u"The Harbour"_s, u"Harbour Morning"_s}));
        QCOMPARE(names(all, all.named(u"morning pier"_s, u"en"_s, true)), QStringList{u"Harbour Morning"_s});
        QCOMPARE(names(all, all.named(u"etoiles dete"_s, u"en"_s, true)), QStringList{u"Les Étoiles d'été"_s});
        QCOMPARE(names(all, all.named(u"ÉTOILES"_s, u"en"_s, true)), QStringList{u"Les Étoiles d'été"_s});
        QCOMPARE(all.named(u"seagulls"_s, u"en"_s, false).size(), 0);
        QCOMPARE(all.named(u"seagulls"_s, u"en"_s, true).size(), 1);
    }
    void aFeedIsRead()
    {
        const Feed one = readFeed(feed(
            item("1", "First &amp; foremost", "<pubDate>Fri, 25 Dec 2026 05:00:00 GMT</pubDate><itunes:duration>1:02:03</itunes:duration>")
            + item("2", "Second &ndash; caf&eacute;", "<pubDate>Sat, 26 Dec 2026 05:00:00 -0500</pubDate><itunes:duration>62:03</itunes:duration><itunes:explicit>yes</itunes:explicit><description><![CDATA[<p>One</p><p>Two &amp; three</p>]]></description>")
            + item("3", "At home", {}, "http://192.168.1.1/a.mp3")
            + item("4", "A file", {}, "file:///etc/passwd")
            + "<item><title>Words alone</title></item>"
            + "<item><title>A film</title><enclosure type=\"video/mp4\" url=\"https://sound.example.com/v.mp4\"/></item>"
            + "<podcast:liveItem><title>Tonight</title><enclosure type=\"audio/mpeg\" url=\"https://sound.example.com/live\"/></podcast:liveItem>",
            "<itunes:image href=\"http://img.example.com/c.jpg\"/><itunes:type>serial</itunes:type><description>All about it</description>"), u"https://feeds.example.com/harbour"_s);
        QCOMPARE(one.show.name, u"Harbour Morning"_s);
        QCOMPARE(one.show.by, u"Pier Radio"_s);
        QCOMPARE(one.show.cover, u"https://img.example.com/c.jpg"_s);
        QCOMPARE(one.about, u"All about it"_s);
        QVERIFY(one.inOrder);
        QCOMPARE(one.episodes.size(), 2);
        QCOMPARE(one.episodes[0].name, u"Second – café"_s); // The newest first
        QCOMPARE(one.episodes[0].about, u"One\nTwo & three"_s);
        QCOMPARE(one.episodes[0].length, 3723);
        QCOMPARE(one.episodes[0].day, QDateTime(QDate(2026, 12, 26), QTime(10, 0), QTimeZone::UTC).toSecsSinceEpoch());
        QVERIFY(one.episodes[0].grown);
        QCOMPARE(one.episodes[1].name, u"First & foremost"_s);
        QCOMPARE(one.episodes[1].length, 3723);
        QCOMPARE(one.episodes[1].address, u"https://sound.example.com/1.mp3"_s);
    }
    void aBadFeedIsReadAsFarAsItGoes()
    {
        const QString at = u"https://feeds.example.com/x"_s;
        // A "&" alone
        QCOMPARE(readFeed(feed(item("1", "Salt & pepper") + item("2", "Two")), at).episodes.size(), 2);
        // Broken off
        QCOMPARE(readFeed(feed(item("1", "One") + item("2", "Two")).chopped(40), at).episodes.size(), 1);
        QVERIFY(readFeed("<html><head><title>Sign in</title></head></html>", at).show.name.isEmpty());
        QVERIFY(readFeed({}, at).show.name.isEmpty());
        // A few words that grow into gigabytes
        const QByteArray bomb = "<?xml version=\"1.0\"?><!DOCTYPE r [<!ENTITY a \"xxxxxxxxxx\"><!ENTITY b \"&a;&a;&a;&a;&a;&a;\">]>" + feed(item("1", "&b;")).sliced(21);
        QVERIFY(readFeed(bomb, at).show.name.isEmpty());
        // Each that is open costs memory, and so this one is not read to its end.
        QVERIFY(readFeed(feed(item("1", "One") + QByteArray("<a>").repeated(1500)), at).episodes.isEmpty());
        // Deeper than anything real
        QVERIFY(readFeed(feed(QByteArray("<a>").repeated(100'000)), at).episodes.isEmpty());
        QCOMPARE(readFeed(feed(QByteArray("<a>").repeated(200) + QByteArray("</a>").repeated(200) + item("1", "One")), at).episodes.size(), 1);
        QCOMPARE(readFeed(feed(item("1", "One").repeated(5000)), at).episodes.size(), 3000);
    }
    void onesPlaceIsKept()
    {
        QTemporaryDir folder;
        const QString file = folder.filePath(u"marks.json"_s);
        {
            Marks marks(file);
            marks.set(u"a"_s, 600, 3600);
            marks.set(u"b"_s, 3590, 3600);
            marks.set(u"c"_s, 50, 100); // The last minute, but not its end
            marks.setDone(u"d"_s, true);
        }
        Marks marks(file);
        QCOMPARE(marks.of(u"a"_s).at, 600);
        QVERIFY(!marks.of(u"a"_s).done);
        QVERIFY(marks.of(u"b"_s).done);
        QCOMPARE(marks.of(u"b"_s).at, 0);
        QVERIFY(!marks.of(u"c"_s).done);
        QVERIFY(marks.of(u"d"_s).done);
        marks.setDone(u"d"_s, false);
        QVERIFY(!marks.of(u"d"_s).done);
        marks.forget();
        QCOMPARE(Marks(file).of(u"a"_s).at, 0);
    }
    void nothingIsFetchedWithoutEnd()
    {
        Server server;
        const QString much = u"https://feeds.example.com/much"_s, little = u"https://feeds.example.com/little"_s;
        server.answers = {{much, QByteArray(300'000, 'x')}, {little, QByteArray(900, 'x')}};
        QNetworkAccessManager net;
        for (const QString &address : {much, little}) {
            std::unique_ptr<QNetworkReply> reply(askWebsite(net, address, 1000, server.way()));
            QTRY_VERIFY(reply->isFinished());
            QCOMPARE(reply->error() == QNetworkReply::NoError, address == little);
        }
    }
    void aChildSeesNothingForGrownUps()
    {
        QTemporaryDir folder;
        Server server;
        const QString from = u"https://lists.example.com/podcasts-1.gz"_s, rude = u"https://feeds.example.com/rude"_s, said = u"https://feeds.example.com/said"_s;
        // One is marked only in the list, the other only in its feed, and both as a whole.
        server.answers = {{from, packed(list)}, {rude, feed(item("1", "One"))}, {said, feed(item("1", "One"), "<itunes:explicit>yes</itunes:explicit>")}};
        {
            Kept kept(folder.filePath(u"kept.json"_s));
            Marks marks(folder.filePath(u"marks.json"_s));
            // From a time when nobody knew.
            for (const QString &address : {rude, said}) {
                kept.setShow({.feed = address, .name = u"Show"_s}, true);
                kept.heard({.kind = u"episode"_s, .album = address + u"\n1"_s, .name = u"One"_s, .feed = address, .address = u"https://sound.example.com/1.mp3"_s});
            }
            for (const QString &address : {rude, said}) {
                QFile::remove(folder.filePath(u"podcasts-1.gz"_s));
                Podcasts all(&kept, &marks, folder.path(), from, u"en"_s, server.way());
                all.setGrown(true);
                // From the first page, so that nobody has asked for the list yet.
                all.open(address);
                QTRY_VERIFY(all.show()[u"grown"_s].toBool());
                QTRY_COMPARE(all.episodes(), 1);
                all.setGrown(false);
                QCOMPARE(all.episodes(), 0);
            }
        }
        {
            // Kept unmarked, and then the list has the mark: it is enough that the list is opened.
            QTemporaryDir other;
            Kept kept(other.filePath(u"kept.json"_s));
            Marks marks(other.filePath(u"marks.json"_s));
            kept.setShow({.feed = rude, .name = u"Show"_s}, true);
            Podcasts all(&kept, &marks, other.path(), from, u"en"_s, server.way());
            all.look();
            QTRY_VERIFY(all.count() > 0);
            QVERIFY(kept.shows()[0].grown);
            // Opened once, and kept from the list later.
            all.setGrown(true);
            all.open(said);
            QTRY_COMPARE(all.episodes(), 1);
            all.open(rude);
            QTRY_COMPARE(all.episodes(), 1);
            kept.setShow({.feed = said, .name = u"Show"_s}, true);
            all.setGrown(false);
            all.open(said);
            QVERIFY(all.show()[u"grown"_s].toBool());
            QTRY_VERIFY(!all.opening());
            QCOMPARE(all.episodes(), 0);
            QVERIFY(kept.shows()[1].grown);
        }
        const Kept again(folder.filePath(u"kept.json"_s));
        QCOMPARE(again.shows().size(), 2);
        QCOMPARE(again.lately().size(), 2);
        for (const Show &one : again.shows())
            QVERIFY(one.grown);
        for (const Kept::Heard &one : again.lately())
            QVERIFY(one.grown);
    }
    void podcastsSurviveAnOlderSystem()
    {
        QTemporaryDir folder;
        const QString file = folder.filePath(u"kept.json"_s);
        const auto album = [](const QString &id) { return Kept::Heard{.kind = u"album"_s, .album = id, .name = id}; };
        {
            Kept kept(file);
            kept.setShow({.feed = u"https://feeds.example.com/harbour"_s, .name = u"Harbour"_s}, true);
            kept.heard(album(u"a"_s));
            kept.heard({.kind = u"episode"_s, .album = u"e"_s, .name = u"One"_s, .feed = u"https://feeds.example.com/harbour"_s, .address = u"https://sound.example.com/1.mp3"_s});
            kept.heard(album(u"b"_s));
        }
        const auto ids = [&] { QStringList out; const Kept kept(file); for (const Kept::Heard &one : kept.lately()) out << one.id(); return out; };
        QCOMPARE(ids(), (QStringList{u"b"_s, u"e"_s, u"a"_s}));
        // What an older app leaves behind: only what it knows.
        QFile old(file);
        QVERIFY(old.open(QIODevice::ReadOnly) && !old.readAll().contains("episode"));
        old.close();
        QVERIFY(old.open(QIODevice::WriteOnly) && old.write("{\"form\":1,\"stations\":[],\"lately\":[{\"kind\":\"album\",\"album\":\"c\",\"name\":\"c\"}]}") > 0);
        old.close();
        QCOMPARE(ids(), (QStringList{u"c"_s, u"e"_s}));
        QCOMPARE(Kept(file).shows().size(), 1);
    }
    void podcastsComeAndStay()
    {
        QTemporaryDir folder;
        Server server;
        const QString from = u"https://lists.example.com/podcasts-1.gz"_s, harbour = u"https://feeds.example.com/harbour"_s;
        server.answers = {{from, packed(list)}, {harbour, feed(item("1", "One") + item("2", "Two", "<itunes:explicit>true</itunes:explicit>"))}};
        Kept kept(folder.filePath(u"kept.json"_s));
        Marks marks(folder.filePath(u"marks.json"_s));
        {
            Podcasts all(&kept, &marks, folder.path(), from, u"en_CA"_s, server.way());
            QCOMPARE(server.asked.size(), 0); // Not before somebody wants it.
            all.look();
            QVERIFY(all.looking());
            QTRY_COMPARE(all.count(), 3); // Nobody knows who is there: as for a child.
            all.setGrown(true);
            QCOMPARE(all.count(), 4);
            all.setSearch(u"brettspiele"_s);
            QCOMPARE(all.count(), 1);
            all.setSearch({});
            all.open(harbour);
            QVERIFY(all.opening());
            QCOMPARE(all.show()[u"name"_s].toString(), u"Harbour Morning"_s);
            QTRY_COMPARE(all.episodes(), 2);
            all.setDone(1, true);
            QVERIFY(all.episode(1)[u"done"_s].toBool());
            QVERIFY(!all.episode(0)[u"done"_s].toBool());
            all.setGrown(false);
            QCOMPARE(all.episodes(), 1);
            all.keep(harbour, true);
            QVERIFY(all.isOwn(harbour));
            all.open(u"https://feeds.example.com/brett"_s);
            QTRY_VERIFY(all.missing());
            // Nothing that is home is asked.
            const auto asked = server.asked.size();
            all.open(u"https://192.168.1.1/feed"_s);
            QCOMPARE(server.asked.size(), asked);
        }
        // The next time there is no internet, and then something that is no list.
        for (const QByteArray &answer : {QByteArray(), "<html>Sign in</html>"_ba}) {
            server.answers = {{from, answer}};
            Podcasts all(&kept, &marks, folder.path(), from, u"en"_s, server.way());
            all.patience = 0;
            const auto asked = server.asked.size();
            all.look();
            QTRY_COMPARE(all.count(), 3);
            QTRY_COMPARE(server.asked.size(), asked + 1);
            QTest::qWait(0);
            QVERIFY(!all.silent());
        }
        Kept again(folder.filePath(u"kept.json"_s));
        QCOMPARE(again.shows().size(), 1);
        QCOMPARE(again.shows()[0].name, u"Harbour Morning"_s);
        QTemporaryDir empty;
        Podcasts none(&again, &marks, empty.path(), from, u"en"_s, server.way());
        none.look();
        QTRY_VERIFY(none.silent());
        QVERIFY(!none.looking());
    }
};

QTEST_GUILESS_MAIN(ShowsTest)
#include "shows.moc"
