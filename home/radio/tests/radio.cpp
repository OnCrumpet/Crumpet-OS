// What needs neither a screen nor a player: which stations are shown and how they are called, how albums are
// made out of songs, what is asked of Radio Browser, and what is kept. All stations and songs are invented.
#include "../src/finder.h"
#include "../src/kept.h"
#include "../src/songs.h"
#include <QDir>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace stations;

static QJsonObject entry(const QString &id, const QString &name, const QString &address = {}, const QString &tags = {}, int clicks = 0)
{
    return {{u"stationuuid"_s, id}, {u"name"_s, name}, {u"url_resolved"_s, address.isEmpty() ? u"https://"_s + id + u".example.org/live"_s : address}, {u"countrycode"_s, u"CA"_s}, {u"tags"_s, tags}, {u"clickcount"_s, clicks}};
}
static QByteArray answer(const QJsonArray &all) { return QJsonDocument(all).toJson(); }
static QStringList namesOf(const QList<Station> &all)
{
    QStringList names;
    for (const Station &one : all)
        names << one.name;
    return names;
}

/// In the place of Radio Browser. ANSWERS by the beginning of what is asked for.
class Server : public QTcpServer
{
public:
    QList<std::pair<QString, QByteArray>> answers;
    QStringList asked;
    QByteArray heard;
    Server()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *line = nextPendingConnection();
            connect(line, &QTcpSocket::readyRead, this, [this, line] {
                const QByteArray said = line->readAll();
                heard += said;
                const QString what = QString::fromUtf8(said.split(' ').value(1));
                asked << what;
                QByteArray body;
                for (const auto &[start, one] : answers)
                    if (body.isNull() && what.startsWith(start))
                        body = one;
                line->write(body.isNull() ? "HTTP/1.1 503 No\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"_ba : "HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                line->disconnectFromHost();
            });
        });
    }
    QString address() const { return u"http://127.0.0.1:"_s + QString::number(serverPort()); }
};

class RadioTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void namesAreWithoutWhatIsNoName_data()
    {
        QTest::addColumn<QString>("said");
        QTest::addColumn<QString>("name");
        for (const auto &[said, name] : std::initializer_list<std::pair<const char *, const char *>>{
                 {"Harbour Radio (AAC 192)", "Harbour Radio"}, {"Harbour Radio [MP3 128k]", "Harbour Radio"}, {"Harbour Radio [AAC 128]", "Harbour Radio"}, {"Harbour Radio | HQ", "Harbour Radio"},
                 {"Harbour Radio - 128 Kbps", "Harbour Radio"}, {"# Harbour Radio", "Harbour Radio"}, {"- 0 N - Harbour Radio", "Harbour Radio"}, {"__ Harbour   Radio", "Harbour Radio"},
                 // What belongs to the name stays.
                 {"Harbour 101", "Harbour 101"}, {"Radio 100", "Radio 100"}, {"98.1 Harbour FM", "98.1 Harbour FM"}, {"1 Harbour", "1 Harbour"}, {"HD", "HD"}, {"Радио Гавань", "Радио Гавань"}, {"ハーバーラジオ", "ハーバーラジオ"},
                 // Signs that nobody sees
                 {"Har\u200bbour\u202e Radio", "Harbour Radio"}})
            QTest::newRow(said) << QString::fromUtf8(said) << QString::fromUtf8(name);
    }
    void namesAreWithoutWhatIsNoName()
    {
        QFETCH(QString, said);
        QTEST(cleaned(said), "name");
    }
    /// What strangers write, as often as a list has names, and faster than anybody would notice.
    void oddNamesTakeNoTime()
    {
        for (const QString &sign : {u"*"_s, u"."_s, u"- "_s, u"0 "_s, u"0-"_s, u"("_s, u"aac+ "_s, u"aac++"_s, u"mp3 "_s, u"128 "_s, u"_|"_s})
            for (const QString &end : {u"(News) N"_s, u"\u2605 Radio"_s, u"["_s, u"x"_s})
                for (const int often : {30, 90, 5000}) {
                    // A list has 400 of them. The best of five, as this machine may be busy.
                    qint64 best = 1'000'000'000;
                    for (int i = 0; i < 5; ++i) {
                        QElapsedTimer clock;
                        clock.start();
                        cleaned(sign.repeated(often) + end);
                        nowOf(sign.repeated(often) + end, u"Harbour"_s);
                        best = qMin(best, clock.nsecsElapsed());
                    }
                    QVERIFY2(best < 8'000'000, qPrintable(sign + end + u' ' + QString::number(often) + u": "_s + QString::number(best / 1000) + u" us"_s));
                }
    }
    void nothingAtHomeIsOpened()
    {
        for (const char *good : {"https://radio.example.org/live", "http://radio.example.org:8000/a?b=c", "http://93.184.216.34/live", "http://[2606:2800:220:1::1]/live"})
            QVERIFY2(isOutside(QString::fromLatin1(good)), good);
        for (const char *bad : {"http://192.168.1.1/reboot", "http://10.0.0.5/", "http://172.16.3.3/", "http://127.0.0.1:631/", "http://127.1/", "http://2130706433/", "http://0x7f000001/", "http://0x7f.1/", "http://169.254.1.1/", "http://100.64.0.1/",
                 "http://0.0.0.0/", "http://[::1]/", "http://[fe80::1]/", "http://[fd00::1]/", "http://[::ffff:192.168.1.1]/", "http://[64:ff9b::7f00:1]/", "http://router/", "http://printer.local/", "http://fritz.box/", "http://nas.lan./", "http://localhost/",
                 "file:///etc/passwd", "ftp://radio.example.org/", "https://a:b@radio.example.org/", "rtsp://radio.example.org/", "", "live", "http://"})
            QVERIFY2(!isOutside(QString::fromLatin1(bad)), bad);
    }
    void whatStrangersWroteIsLookedAt()
    {
        bool good = false;
        auto odd = entry(u"b"_s, u"No address"_s, u"http://192.168.0.1/"_s);
        auto second = entry(u"c"_s, u"The other address"_s, u"http://192.168.0.1/"_s);
        second[u"url"_s] = u"http://radio.example.org/c"_s;
        const auto all = read(answer({entry(u"a"_s, u"Harbour"_s, {}, u"Smooth Jazz, NEWS ,x"_s, 7), odd, second, entry(u"d"_s, u" "_s), 5, u"x"_s, QJsonObject()}), &good);
        QVERIFY(good);
        QCOMPARE(namesOf(all), (QStringList{"Harbour", "The other address"}));
        QCOMPARE(all[0].kinds, (QStringList{"news", "jazz"}));
        QCOMPARE(all[1].address, "http://radio.example.org/c");
        read("<html>", &good);
        QVERIFY(!good);
        read("{}", &good);
        QVERIFY(!good);
    }
    void whatPeopleKnowComesFirst()
    {
        const auto all = read(answer({entry(u"1"_s, u"Alpha"_s, {}, {}, 10), entry(u"2"_s, u"Harbour 3"_s, {}, {}, 5), entry(u"3"_s, u"Harbour 30"_s, {}, {}, 50), entry(u"4"_s, u"The Lighthouse West"_s, {}, {}, 1),
            entry(u"5"_s, u"HARBOUR-3"_s, {}, {}, 4), entry(u"6"_s, u"Radio Alphabet"_s, {}, {}, 3), entry(u"7"_s, u"Alphabet"_s, {}, {}, 2), entry(u"8"_s, u"Twin"_s, u"https://1.example.org/live"_s, {}, 1), entry(u"9"_s, u"Harbour 3 West"_s)}));
        QCOMPARE(namesOf(arrange(all, {})), (QStringList{"Harbour 30", "Alpha", "Harbour 3", "Radio Alphabet", "The Lighthouse West", "Harbour 3 West"}));
        QCOMPARE(namesOf(arrange(all, {"Lighthouse", "Not there", "harbour-3"})).first(3), (QStringList{"The Lighthouse West", "Harbour 3", "Harbour 30"}));
    }
    void aStationSaysWhatItPlays()
    {
        QCOMPARE(nowOf(u" - The Tin Lanterns - Evening Walk "_s, u"Harbour"_s), "The Tin Lanterns - Evening Walk");
        for (const char *nothing : {"", " - ", "Harbour", "harbour (AAC 128)", "https://harbour.example.org", "adw_ad='true'", "text=\"spot\" x"})
            QVERIFY2(nowOf(QString::fromLatin1(nothing), u"Harbour"_s).isEmpty(), nothing);
    }
    void theListOfKnownStationsIsWhole()
    {
        QFile file(QStringLiteral(RADIO_DIR "/known.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto all = QJsonDocument::fromJson(file.readAll()).object();
        QVERIFY(all.size() > 30);
        QVERIFY(all.contains(QString()));
        for (auto one = all.begin(); one != all.end(); ++one) {
            QVERIFY2(one.key().isEmpty() || (one.key().size() == 2 && one.key() == one.key().toUpper()), qPrintable(one.key()));
            QVERIFY2(!one->toArray().isEmpty(), qPrintable(one.key()));
            for (const auto &name : one->toArray()) // Otherwise it never fits what is shown.
                QCOMPARE(cleaned(name.toString()), name.toString());
        }
    }

    void songsBecomeAlbums()
    {
        using namespace songs;
        const auto song = [](const char *path, const char *title = "", const char *artist = "", const char *album = "", int number = 0, bool picture = false) {
            const QString where = QString::fromLatin1(path);
            return Song{.path = where, .folder = where.section(u'/', 0, -2), .size = 9, .date = 5, .title = QString::fromLatin1(title), .artist = QString::fromLatin1(artist), .album = QString::fromLatin1(album), .number = number, .picture = picture};
        };
        const auto told = [](const QList<Album> &albums) {
            QStringList out;
            for (const Album &album : albums) {
                QStringList list;
                for (const Song &one : album.songs)
                    list << one.title;
                out << (album.loose ? u"*"_s : album.name) + u" by "_s + album.by + u" ["_s + list.join(u", "_s) + u"] "_s + (album.cover.isEmpty() ? album.inside < 0 ? u"-"_s : u"inside "_s + QString::number(album.inside) : album.cover);
            }
            return out;
        };
        const QStringList tops{u"/m"_s};
        // By their numbers, and those of the second disc behind.
        QCOMPARE(told(albumsOf({song("/m/T/CD 2/01 c.mp3", "c", "Tin", "Walk", 1), song("/m/T/CD1/b.mp3", "b", "Tin", "Walk", 2), song("/m/T/CD1/a.mp3", "a", "Tin", "Walk", 1)}, {{u"/m/T/cover.jpg"_s, u"/m/T"_s}}, tops)), QStringList{"Walk by Tin [a, b, c] /m/T/cover.jpg"});
        // Without any words inside: by the folder and the names of the files.
        QCOMPARE(told(albumsOf({song("/m/Blue_Kitchen/10 - Ten.mp3"), song("/m/Blue_Kitchen/2. Two.mp3"), song("/m/x.mp3"), song("/m/99 Lanterns.mp3")}, {}, tops)), (QStringList{"Blue Kitchen by  [Two, Ten] -", "* by  [Lanterns, x] -"}));
        // By many: that is nobody's album. Two called the same are two.
        QCOMPARE(told(albumsOf({song("/m/a/1.mp3", "1", "Tin", "Live", 1), song("/m/a/2.mp3", "2", "Moss", "Live", 2), song("/m/b/1.mp3", "3", "Ada", "Live", 1, true)}, {}, tops)), (QStringList{"Live by  [1, 2] -", "Live by Ada [3] inside 0"}));
        // A stick with one album and nothing else, and one with several in one folder.
        QCOMPARE(told(albumsOf({song("/m/1.mp3", "1", "Tin", "Walk", 1)}, {{u"/m/cover.jpg"_s, u"/m"_s}, {u"/m/me.jpg"_s, u"/m"_s}}, tops)), QStringList{"Walk by Tin [1] /m/cover.jpg"});
        QCOMPARE(told(albumsOf({song("/m/1.mp3", "1", "Tin", "Walk", 1), song("/m/2.mp3", "2", "Ada", "Blue", 1)}, {{u"/m/cover.jpg"_s, u"/m"_s}}, tops)), (QStringList{"Walk by Tin [1] -", "Blue by Ada [2] -"}));
        // A photo that lies there is less sure than the picture inside, and better than nothing.
        QCOMPARE(told(albumsOf({song("/m/a/1.mp3", "1", "Tin", "Walk", 1, true)}, {{u"/m/a/me.jpg"_s, u"/m/a"_s}}, tops)), QStringList{"Walk by Tin [1] inside 0"});
        QCOMPARE(told(albumsOf({song("/m/a/1.mp3", "1", "Tin", "Walk", 1)}, {{u"/m/a/me.jpg"_s, u"/m/a"_s}}, tops)), QStringList{"Walk by Tin [1] /m/a/me.jpg"});
        QVERIFY(isSong(u"A.MP3"_s));
        QVERIFY(!isSong(u"._a.mp3"_s));
        QVERIFY(!isSong(u"mp3"_s));
        QVERIFY(!isSong(u"a.jpg"_s));
        QCOMPARE(titleOf(u"/a/01-02 The_Fog.mp3"_s), "The Fog");
        QCOMPARE(titleOf(u"/a/1999.mp3"_s), "1999");
        QVERIFY(finds(u"evéning tin"_s, {u"Evening Walk"_s, u"The Tin Lanterns"_s}));
        QVERIFY(!finds(u"evening moss"_s, {u"Evening Walk"_s, u"The Tin Lanterns"_s}));
        const Song whole{.path = u"/a/b.mp3"_s, .folder = u"/a"_s, .size = 5'000'000'000, .date = 1'700'000'000'000, .title = u"t"_s, .artist = u"r"_s, .album = u"l"_s, .by = u"y"_s, .number = 1, .disc = 2, .year = 1999, .length = 60, .picture = true, .known = true};
        QCOMPARE(songs::unpack(songs::pack(whole)), whole);
    }

    void aCountryIsAskedForOnce()
    {
        QTemporaryDir folder;
        Server server;
        server.answers = {{u"/json/stations/search?countrycode=CA"_s, answer({entry(u"a"_s, u"Harbour"_s)})}, {u"/json/stations/search?hide"_s, answer({entry(u"w"_s, u"World"_s)})}};
        Finder finder(folder.path(), {server.address()});
        QStringList got;
        int called = 0;
        bool good = false;
        const auto done = [&](const QList<Station> &all, bool is) { got = namesOf(all); good = is; ++called; };
        finder.country(u"CA"_s, false, done);
        QTRY_COMPARE(called, 1);
        QCOMPARE(got, QStringList{"Harbour"});
        QVERIFY(good);
        // It says what it is, and nothing about who asks.
        QVERIFY(server.heard.contains("User-Agent: CrumpetOS-Listen/1.0\r\n"));
        QVERIFY(!server.heard.toLower().contains("accept-language: "_ba + QLocale().bcp47Name().toLatin1()) || QLocale().bcp47Name() == "en"_L1);
        finder.country(u"CA"_s, false, done);
        QCOMPARE(called, 2);
        QCOMPARE(server.asked.size(), 1);
        finder.country(u"CA"_s, true, done);
        QTRY_COMPARE(called, 3);
        QCOMPARE(server.asked.size(), 2);
        // The whole world
        finder.country({}, false, done);
        QTRY_COMPARE(called, 4);
        QCOMPARE(got, QStringList{"World"});
        // Without an answer there are those of the last time.
        server.answers.clear();
        finder.country(u"CA"_s, true, done);
        QTRY_COMPARE(called, 5);
        QCOMPARE(got, QStringList{"Harbour"});
        QVERIFY(!good);
        // It becomes the name of a file.
        const auto asked = server.asked.size();
        for (const char *odd : {"../", "ca", "C", "CAN", "A/"})
            finder.country(QString::fromLatin1(odd), true, done);
        QCOMPARE(called, 10);
        QCOMPARE(server.asked.size(), asked);
    }
    void nobodyWaitsForWhatWasThere()
    {
        QTemporaryDir folder;
        Server server;
        const auto say = [&](const QString &name) { server.answers = {{u"/json/stations/search?countrycode=CA"_s, answer({entry(u"a"_s, name)})}}; };
        say(u"Harbour"_s);
        Finder finder(folder.path(), {server.address()});
        QStringList got;
        QList<bool> good;
        const auto done = [&](const QList<Station> &all, bool is) { got = namesOf(all); good << is; };
        finder.country(u"CA"_s, false, done);
        QTRY_COMPARE(good.size(), 1);
        // From now on everything that is kept is old.
        finder.patience = 0;
        say(u"Lighthouse"_s);
        finder.country(u"CA"_s, false, done);
        QCOMPARE(good.size(), 2); // At once.
        QCOMPARE(got, QStringList{"Harbour"});
        QFile kept(folder.filePath(u"stations-CA.json"_s));
        const auto isNew = [&] { QFile file(kept.fileName()); return file.open(QIODevice::ReadOnly) && file.readAll().contains("Lighthouse"); };
        QTRY_VERIFY(isNew());
        QCOMPARE(good.size(), 2); // And not replaced while somebody looks at it.
        // Nobody answers: the same ones, and it says so.
        server.answers.clear();
        finder.country(u"CA"_s, false, done);
        QCOMPARE(got, QStringList{"Lighthouse"});
        QTRY_COMPARE(good, (QList<bool>{true, true, true, false}));
        QCOMPARE(got, QStringList{"Lighthouse"});
        // Too old to be shown without a word.
        QVERIFY(kept.open(QIODevice::ReadWrite) && kept.setFileTime(QDateTime::currentDateTime().addDays(-31), QFileDevice::FileModificationTime));
        kept.close();
        finder.country(u"CA"_s, false, done);
        QCOMPARE(good.size(), 4);
        QTRY_COMPARE(good.size(), 5);
        QVERIFY(!good.last());
    }

    void theNextServerIsAsked()
    {
        QTemporaryDir folder;
        Server broken, page, right;
        page.answers = {{u"/"_s, "<html>Sign in to this Wi-Fi</html>"}};
        right.answers = {{u"/json/stations/search?name=a%26b%20c&"_s, answer({entry(u"a"_s, u"Harbour"_s)})}, {u"/json/stations/byuuid/x%2Fy"_s, answer({entry(u"x"_s, u"Moved"_s)})}, {u"/json/url/"_s, "{}"}};
        Finder finder(folder.path(), {broken.address(), page.address(), right.address()});
        QStringList got;
        const auto done = [&](const QList<Station> &all, bool) { got = namesOf(all); };
        finder.named(u"a&b c"_s, done);
        QTRY_COMPARE(got, QStringList{"Harbour"});
        // The one that answered is the first one now.
        const auto before = broken.asked.size() + page.asked.size();
        finder.again(u"x/y"_s, done);
        QTRY_COMPARE(got, QStringList{"Moved"});
        QCOMPARE(broken.asked.size() + page.asked.size(), before);
        finder.count(u"x"_s);
        QTRY_COMPARE(right.asked.last(), "/json/url/x");
    }

    void whatIsKeptStays()
    {
        QTemporaryDir folder;
        const QString file = folder.filePath(u"in/kept.json"_s);
        const Station a{.id = u"a"_s, .name = u"Harbour"_s, .address = u"https://a.example.org/"_s, .about = u"PEI"_s, .kinds = {u"jazz"_s}}, b{.id = u"b"_s, .name = u"Moss"_s, .address = u"https://b.example.org/"_s};
        {
            Kept kept(file);
            kept.setOwn(a, true);
            kept.setOwn(a, true);
            kept.setOwn(b, true);
            kept.heard({.kind = u"station"_s, .station = b});
            kept.heard({.kind = u"album"_s, .album = u"device\nx"_s, .name = u"Walk"_s, .by = u"Tin"_s, .cover = u"c"_s});
            kept.heard({.kind = u"station"_s, .station = b});
        }
        {
            Kept kept(file);
            QCOMPARE(kept.own(), (QList<Station>{a, b}));
            QCOMPARE(kept.lately().size(), 2);
            QCOMPARE(kept.lately()[0].station, b);
            QCOMPARE(kept.lately()[1].cover, "c");
            Station moved = b;
            moved.address = u"https://c.example.org/"_s;
            kept.moved(moved);
            QCOMPARE(kept.own()[1].address, moved.address);
            QCOMPARE(kept.lately()[0].station.address, moved.address);
            kept.setOwn(a, false);
            QVERIFY(!kept.isOwn(u"a"_s));
            for (int i = 0; i < 30; ++i)
                kept.heard({.kind = u"album"_s, .album = QString::number(i)});
            QCOMPARE(kept.lately().size(), Kept::most);
            QCOMPARE(kept.lately()[0].album, "29");
        }
        // Broken: it starts anew, and what was there is still there.
        {
            QFile broken(file);
            QVERIFY(broken.open(QIODevice::WriteOnly));
            broken.write("{\"stations\": [");
        }
        Kept kept(file);
        QVERIFY(kept.own().isEmpty());
        QVERIFY(QFile::exists(file + u".broken"_s));
        // It cannot be written, and somebody hears of it.
        Kept nowhere(u"/proc/nowhere/kept.json"_s);
        QSignalSpy couldNot(&nowhere, &Kept::couldNot);
        nowhere.setOwn(a, true);
        QCOMPARE(couldNot.size(), 1);
    }

    /// Each text of the app is there in all languages, and none that is not used any more.
    void allTextsAreTranslated()
    {
        const QDir here(QStringLiteral(RADIO_DIR));
        const auto textOf = [](const QString &path) { QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
        QSet<QString> texts;
        const auto gather = [&](const QString &path) {
            static const QRegularExpression text("(?:\\btr|qsTr|translate)\\((?:\"\", )?\"((?:[^\"\\\\]|\\\\.)*)\"\\)");
            for (auto found = text.globalMatch(QString::fromUtf8(textOf(path))); found.hasNext();)
                texts << found.next().captured(1);
        };
        for (const char *folder : {"ui", "src"})
            for (const QString &name : QDir(here.filePath(folder)).entryList({"*.qml", "*.cpp", "*.h"}))
                gather(here.filePath(folder) + '/' + name);
        // What this app takes from its neighbours.
        for (const char *file : {"../photos/src/drives.cpp", "../photos/src/looks.h", "../files/src/network.cpp", "../ui/Keyboard.qml"})
            gather(here.filePath(file));
        QVERIFY(texts.size() > 80);
        const auto files = QDir(here.filePath("words")).entryList({"*.json"});
        QCOMPARE(files.size(), 11); // English needs none.
        const QByteArray tile = textOf(here.filePath("session/io.github.oncrumpet.radio.desktop"));
        for (const QString &name : files) {
            const auto words = QJsonDocument::fromJson(textOf(here.filePath("words/" + name))).object();
            for (const QString &text : std::as_const(texts)) {
                const QString said = words[text].toString();
                QVERIFY2(!said.isEmpty(), qPrintable(name + " lacks: " + text));
                for (const char *part : {"%1", "%2"})
                    QVERIFY2(text.contains(part) == said.contains(part), qPrintable(name + ": " + said));
            }
            for (const QString &text : words.keys())
                QVERIFY2(texts.contains(text), qPrintable(name + " has what is not used: " + text));
            for (const char *line : {"Name[", "Comment["})
                QVERIFY2(tile.contains(line + name.section('.', 0, 0).toLatin1() + "]="), qPrintable(name));
        }
    }
};
QTEST_GUILESS_MAIN(RadioTest)
#include "radio.moc"
