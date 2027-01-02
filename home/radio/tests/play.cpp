// The app without its screens, with a real mpv, a station that the test sends itself and songs that ffmpeg
// makes. Without the wall of cell.cpp, which does not work everywhere a test runs: the image is asked about
// that (tools/checks/tv/radio.sh).
#include "../src/covers.h"
#include "../src/remote.h"
#include <QDir>
#include <QImage>
#include <QProcess>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <csignal>

using namespace Qt::StringLiterals;

static QStringList noWall(const QStringList &, bool) { return {}; }
static QStringList noWallForOne(const QString &) { return {}; }

/// A radio station: it sends one second of sound after the other, and says what it plays.
class Station : public QTcpServer
{
public:
    QByteArray sound, says = "Tin Lanterns - Evening Walk";
    /// What "/list" says. Under "/gone" there is nothing.
    QByteArray list;
    bool on = true;
    int listeners = 0, came = 0;
    QList<QTcpSocket *> lines;
    QByteArrayList asked;
    explicit Station(const QByteArray &mp3) : sound(mp3)
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *line = nextPendingConnection();
            ++listeners;
            ++came;
            lines << line;
            connect(line, &QTcpSocket::disconnected, this, [this, line] { --listeners; lines.removeAll(line); line->deleteLater(); });
            connect(line, &QTcpSocket::readyRead, this, [this, line] {
                const QByteArray path = line->readAll().split(' ').value(1);
                asked << path;
                if (path == "/list") {
                    line->write("HTTP/1.1 200 OK\r\nContent-Type: audio/x-mpegurl\r\nContent-Length: " + QByteArray::number(list.size()) + "\r\nConnection: close\r\n\r\n" + list);
                    line->disconnectFromHost();
                    return;
                }
                if (!on || path == "/gone") {
                    line->write("HTTP/1.1 404 No\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                    line->disconnectFromHost();
                    return;
                }
                line->write("HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\nicy-metaint: 4000\r\nConnection: close\r\n\r\n");
                auto *more = new QTimer(line);
                const auto send = [this, line, at = 0]() mutable {
                    if (line->bytesToWrite() > 100'000)
                        return;
                    for (int i = 0; i < 8; ++i) {
                        QByteArray part = sound.mid(at, 4000);
                        at = part.size() < 4000 ? 4000 - int(part.size()) : at + 4000;
                        if (part.size() < 4000)
                            part += sound.first(at);
                        QByteArray text = "StreamTitle='" + says + "';";
                        text += QByteArray((16 - text.size() % 16) % 16, '\0');
                        line->write(part + char(text.size() / 16) + text);
                    }
                };
                connect(more, &QTimer::timeout, line, send);
                more->start(200);
            });
        });
    }
    void hangUp() { for (QTcpSocket *line : std::as_const(lines)) line->abort(); }
    QString address(const QString &path = u"/live"_s) const { return u"http://127.0.0.1:"_s + QString::number(serverPort()) + path; }
};

/// In the place of Radio Browser, with one answer for everything.
class Browser : public QTcpServer
{
public:
    QByteArray answer = "[]";
    /// What it gets no answer to, by a word in it.
    QString ignores;
    /// And where the connection breaks off.
    QString drops;
    /// The answer to a kind in the whole world, if it is another one.
    QByteArray world;
    QStringList asked;
    Browser()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *line = nextPendingConnection();
            connect(line, &QTcpSocket::readyRead, this, [this, line] {
                asked << QString::fromUtf8(line->readAll().split(' ').value(1));
                if (!ignores.isEmpty() && asked.last().contains(ignores))
                    return;
                if (!drops.isEmpty() && asked.last().contains(drops)) {
                    line->abort();
                    return;
                }
                const QByteArray says = !world.isEmpty() && asked.last().contains("tag="_L1) ? world : answer;
                line->write("HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(says.size()) + "\r\nConnection: close\r\n\r\n" + says);
                line->disconnectFromHost();
            });
        });
    }
    QString address() const { return u"http://127.0.0.1:"_s + QString::number(serverPort()); }
};

/// Where a podcast is: its feed, and an episode that can be fetched from any place in it.
class Maker : public QTcpServer
{
public:
    QByteArray feed, sound;
    /// Only as far as this is sent of the sound, and then the line stays silent. 0 for all.
    qsizetype most = 0;
    bool on = true;
    QStringList asked;
    QList<QTcpSocket *> lines;
    QByteArray cover;
    Maker()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *line = nextPendingConnection();
            lines << line;
            connect(line, &QTcpSocket::disconnected, this, [this, line] { lines.removeAll(line); line->deleteLater(); });
            connect(line, &QTcpSocket::readyRead, this, [this, line] {
                const QString words = QString::fromUtf8(line->readAll());
                static const QRegularExpression range(u"Range: bytes=(\\d+)-"_s, QRegularExpression::CaseInsensitiveOption);
                const auto from = range.match(words);
                const qsizetype start = from.captured(1).toLongLong();
                const bool isFeed = words.contains("feed"_L1);
                asked << (isFeed ? u"feed"_s : QString::number(start));
                if (!on) {
                    line->write("HTTP/1.1 404 No\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                    line->disconnectFromHost();
                    return;
                }
                const QByteArray &all = isFeed ? feed : words.contains(".jpg"_L1) ? cover : sound;
                const QByteArray size = QByteArray::number(all.size());
                line->write((from.hasMatch() ? "HTTP/1.1 206 Part\r\nContent-Range: bytes " + QByteArray::number(start) + '-' + QByteArray::number(all.size() - 1) + '/' + size : "HTTP/1.1 200 OK"_ba)
                    + "\r\nAccept-Ranges: bytes\r\nContent-Length: " + QByteArray::number(all.size() - start) + "\r\nConnection: close\r\n\r\n");
                if (!isFeed && most) {
                    line->write(all.mid(start, qMax<qsizetype>(0, most - start)));
                    return;
                }
                line->write(all.sliced(start));
                line->disconnectFromHost();
            });
        });
    }
    Way way() const { return [at = u"http://127.0.0.1:%1/"_s.arg(serverPort())](const QString &address) { return at + address.section(u'/', -1); }; }
};

class PlayTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_made;
    std::unique_ptr<QTemporaryDir> m_home;
    QString made(const QString &name) const { return m_made.filePath(name); }
    QString at(const QString &path) const { return m_home->filePath(path); }
    bool put(const QString &what, const QString &path) const
    {
        QDir().mkpath(QFileInfo(at(path)).path());
        QFile file(at(path));
        // From yesterday: what is only a moment old, the app looks at again by itself.
        return QFile::copy(made(what), at(path)) && file.open(QIODevice::ReadWrite) && file.setFileTime(QDateTime::currentDateTime().addDays(-1), QFileDevice::FileModificationTime);
    }
    static Track song(const QString &path) { return {.id = path, .address = path, .title = QFileInfo(path).fileName()}; }
    static int run(const QString &program, const QStringList &with) { return QProcess::execute(program, with); }

    /// The app, as main.cpp puts it together.
    struct App {
        QQmlImageProviderBase *none = nullptr;
        std::unique_ptr<Covers> covers;
        std::unique_ptr<Library> library;
        std::unique_ptr<Finder> finder;
        std::unique_ptr<Playlists> playlists;
        std::unique_ptr<Radio> radio;
    };
    App begin(const QString &server = u"http://127.0.0.1:9"_s) const
    {
        App app;
        app.covers = std::make_unique<Covers>(at(u"cache/covers"_s), QStringLiteral(HELPER), noWallForOne);
        app.library = std::make_unique<Library>(app.covers.get(), at(u"data"_s), at(u"cache"_s), QStringLiteral(HELPER), noWallForOne);
        app.finder = std::make_unique<Finder>(at(u"cache"_s), QStringList{server});
        app.radio = std::make_unique<Radio>(app.library.get(), app.finder.get(), noWall, at(u"data"_s), at(u"none"_s), u"CA"_s);
        app.radio->deck()->waits = {50, 50};
        app.playlists = std::make_unique<Playlists>(app.library.get(), at(u"Music/Playlists"_s));
        app.radio->setPlaylists(app.playlists.get());
        return app;
    }
    static QStringList names(const Library &library)
    {
        QStringList all;
        for (int i = 0; i < library.count(); ++i)
            all << library.at(i)[u"name"_s].toString();
        return all;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_made.isValid());
        qputenv("PULSE_SERVER", "unix:/nowhere"); // Nobody is to hear the tests.
        QImage image(300, 300, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(made(u"red.png"_s)));
        image.fill(Qt::blue);
        QVERIFY(image.save(made(u"cover.jpg"_s)));
        const auto make = [&](const QString &name, const QString &length, const QStringList &more) {
            return run(u"ffmpeg"_s, QStringList{u"-v"_s, u"error"_s, u"-y"_s, u"-f"_s, u"lavfi"_s, u"-i"_s, u"sine=frequency=300:duration="_s + length} + more + QStringList{made(name)}) == 0;
        };
        QVERIFY(make(u"station.mp3"_s, u"20"_s, {u"-b:a"_s, u"64k"_s, u"-write_xing"_s, u"0"_s, u"-id3v2_version"_s, u"0"_s}));
        QVERIFY(make(u"short.mp3"_s, u"1.2"_s, {}));
        QVERIFY(make(u"episode.mp3"_s, u"600"_s, {u"-b:a"_s, u"32k"_s}));
        QVERIFY(make(u"long.ogg"_s, u"60"_s, {}));
        for (int i = 1; i <= 2; ++i)
            QVERIFY(make(u"walk%1.mp3"_s.arg(i), u"30"_s, {u"-i"_s, made(u"red.png"_s), u"-map"_s, u"0"_s, u"-map"_s, u"1"_s, u"-disposition:v"_s, u"attached_pic"_s, u"-metadata"_s, u"title=Part %1"_s.arg(i), u"-metadata"_s, u"artist=Tin Lanterns"_s,
                u"-metadata"_s, u"album=Evening Walk"_s, u"-metadata"_s, u"track=%1/2"_s.arg(i), u"-metadata"_s, u"date=1998"_s}));
        QFile broken(made(u"broken.mp3"_s));
        QVERIFY(broken.open(QIODevice::WriteOnly) && broken.write(QByteArray(9000, 'x')) == 9000);
    }
    void init()
    {
        m_home = std::make_unique<QTemporaryDir>();
        qputenv("HOME", m_home->path().toUtf8());
        qputenv("XDG_CONFIG_HOME", at(u".config"_s).toUtf8());
        QDir().mkpath(at(u".config"_s));
        QFile dirs(at(u".config/user-dirs.dirs"_s));
        QVERIFY(dirs.open(QIODevice::WriteOnly));
        dirs.write("XDG_MUSIC_DIR=\"$HOME/Music\"\nXDG_DOWNLOAD_DIR=\"$HOME/Downloads\"\n");
        QDir().mkpath(at(u"Music"_s));
    }

    void aStationIsHeardAndComesBack()
    {
        QFile mp3(made(u"station.mp3"_s));
        QVERIFY(mp3.open(QIODevice::ReadOnly));
        Station station(mp3.readAll());
        Deck deck(noWall);
        deck.waits = {50, 50, 50};
        QSignalSpy failed(&deck, &Deck::failed), silent(&deck, &Deck::silent);
        deck.play({{.station = true, .id = u"a"_s, .address = station.address(), .title = u"Harbour"_s}, {.station = true, .id = u"b"_s, .address = station.address(u"/two"_s), .title = u"Moss"_s}}, 0);
        QCOMPARE(deck.state(), Deck::Opening);
        QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
        // Without a sound service here, and somebody hears of that.
        QTRY_COMPARE(silent.size(), 1);
        QTRY_COMPARE(deck.said(), "Tin Lanterns - Evening Walk");
        QTRY_VERIFY(deck.place() > 0);
        // It is live: nothing is fetched while it is paused.
        deck.pause(true);
        QCOMPARE(deck.state(), Deck::Paused);
        QTRY_COMPARE(station.listeners, 0);
        station.says = "Moss Choir - Green Hours";
        deck.pause(false);
        QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
        QTRY_COMPARE(deck.said(), "Moss Choir - Green Hours");
        // The line breaks.
        const int before = station.came;
        station.hangUp();
        QTRY_VERIFY_WITH_TIMEOUT(station.came > before && deck.state() == Deck::Playing, 30000);
        QCOMPARE(failed.size(), 0);
        // Round and round
        QCOMPARE(deck.track().id, "a");
        deck.step(-1);
        QCOMPARE(deck.track().id, "b");
        QVERIFY(deck.hasNext());
        deck.step(1);
        QCOMPARE(deck.track().id, "a");
        QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
        // Gone for good: it tries, says so once, and can be tried again.
        station.on = false;
        station.hangUp();
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 30000);
        QCOMPARE(deck.state(), Deck::Paused);
        QCOMPARE(deck.track().id, "a");
        station.on = true;
        deck.pause(false);
        QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
    }
    void aStationIsAListOfAddresses()
    {
        QFile mp3(made(u"station.mp3"_s));
        QVERIFY(mp3.open(QIODevice::ReadOnly));
        Station station(mp3.readAll());
        const QByteArray gone = station.address(u"/gone"_s).toLatin1() + '\n', live = station.address().toLatin1() + '\n';
        Deck deck(noWall);
        deck.waits = {};
        QSignalSpy failed(&deck, &Deck::failed);
        const QList<Track> tracks{{.station = true, .id = u"a"_s, .address = station.address(u"/list"_s), .title = u"Harbour"_s}};
        // The first address leads nowhere, the second does.
        station.list = "#EXTM3U\n" + gone + live;
        deck.play(tracks, 0);
        QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
        QCOMPARE(failed.size(), 0);
        QVERIFY(station.asked.contains("/gone"));
        QTRY_VERIFY(deck.place() > 0);
        deck.pause(true);
        QTRY_COMPARE(station.listeners, 0);
        // The address that plays breaks: the next one is for that.
        station.list = "#EXTM3U\n" + live + station.address(u"/second"_s).toLatin1() + '\n';
        deck.pause(false);
        QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
        QVERIFY(!station.asked.contains("/second"));
        QCOMPARE(station.listeners, 1);
        station.hangUp();
        QTRY_VERIFY_WITH_TIMEOUT(station.asked.contains("/second") && deck.state() == Deck::Playing, 30000);
        QCOMPARE(failed.size(), 0);
        deck.pause(true);
        QTRY_COMPARE(station.listeners, 0);
        // None leads anywhere, and that is said once.
        station.list = "#EXTM3U\n" + gone + gone;
        deck.pause(false);
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 20000);
        QCOMPARE(deck.state(), Deck::Paused);
        // There is a limit, and after it mpv does not go on by itself.
        station.asked.clear();
        station.list = "#EXTM3U\n" + gone.repeated(8) + live;
        deck.pause(false);
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 2, 20000);
        QCOMPARE(deck.state(), Deck::Paused);
        // Whatever it began in the same moment ends too.
        QTRY_COMPARE(station.listeners, 0);
        deck.play({tracks.first(), {.station = true, .id = u"b"_s, .address = station.address(), .title = u"Moss"_s}}, 1);
        QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
        QCOMPARE(station.listeners, 1);
    }
    void anAlbumPlaysToItsEnd()
    {
        // Names that mean something to mpv or in an address.
        for (const char *name : {"a.mp3", "b 100% #1?.mp3", "c.mp3", "edl:/%5Bd.mp3"})
            QVERIFY(put(u"short.mp3"_s, u"Music/"_s + QString::fromLatin1(name)));
        QVERIFY(put(u"broken.mp3"_s, u"Music/broken.mp3"_s));
        Deck deck(noWall);
        QSignalSpy finished(&deck, &Deck::finished), failed(&deck, &Deck::failed);
        QStringList heard;
        connect(&deck, &Deck::changed, &deck, [&] { if (deck.state() == Deck::Playing && heard.value(heard.size() - 1) != deck.track().title) heard << deck.track().title; });
        const QString music = at(u"Music/"_s);
        deck.play({song(music + u"edl:/%5Bd.mp3"_s), song(music + u"a.mp3"_s), song(music + u"b 100% #1?.mp3"_s), song(music + u"broken.mp3"_s), song(music + u"gone.mp3"_s), song(music + u"c.mp3"_s), song(music + u"edl:/%5Bd.mp3"_s)}, 0, {music});
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 40000);
        QCOMPARE(heard.join(u"|"_s), "%5Bd.mp3|a.mp3|b 100% #1?.mp3|c.mp3|%5Bd.mp3");
        QCOMPARE(deck.state(), Deck::Nothing);
        QCOMPARE(failed.size(), 0);
        // None can be played: the stick was pulled out.
        QList<Track> gone;
        for (int i = 0; i < 40; ++i)
            gone << song(music + u"no%1.mp3"_s.arg(i));
        deck.play(gone, 0, {music});
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 20000);
        QCOMPARE(deck.state(), Deck::Nothing);
    }
    void oneMovesAboutInASong()
    {
        for (const char *name : {"1.ogg", "2.ogg"})
            QVERIFY(put(u"long.ogg"_s, u"Music/"_s + QString::fromLatin1(name)));
        Deck deck(noWall);
        const QString music = at(u"Music/"_s);
        deck.play({song(music + u"1.ogg"_s), song(music + u"2.ogg"_s)}, 1, {music});
        QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
        QTRY_COMPARE(deck.length(), 60);
        deck.seek(30);
        QTRY_VERIFY(deck.place() >= 31);
        deck.pause(true);
        const int place = deck.place();
        QTest::qWait(1200); // That nothing moves needs time to pass.
        QVERIFY(deck.place() <= place + 1);
        deck.pause(false);
        // Back leads to the beginning first.
        deck.previous();
        QTRY_VERIFY(deck.place() < 5);
        QCOMPARE(deck.at(), 1);
        deck.previous();
        QCOMPARE(deck.at(), 0);
        QVERIFY(deck.hasNext());
        QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
        // A song that breaks mpv costs only itself.
        const auto all = deck.findChildren<QProcess *>();
        QCOMPARE(all.size(), 1);
        ::kill(pid_t(all.first()->processId()), SIGSEGV);
        QTRY_COMPARE(deck.at(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
        // Over the end is the end.
        QTRY_COMPARE(deck.length(), 60);
        deck.seek(900);
        QCOMPARE(deck.place(), 59);
    }

    void aChildHearsNothingForGrownUps()
    {
        Maker maker;
        QFile mp3(made(u"episode.mp3"_s));
        QVERIFY(mp3.open(QIODevice::ReadOnly));
        maker.sound = mp3.readAll();
        // Marked as a whole, and not each episode.
        maker.feed = "<rss><channel><title>Night Harbour</title><itunes:explicit>yes</itunes:explicit><item><title>Fog</title><guid>1</guid><enclosure type=\"audio/mpeg\" url=\"https://sound.example.com/1.mp3\"/></item></channel></rss>";
        const QString feed = u"https://feeds.example.com/feed"_s;
        App app = begin();
        Podcasts podcasts(app.radio->kept(), app.radio->marks(), at(u"cache"_s), u"https://lists.example.com/list"_s, u"en"_s, maker.way());
        app.radio->setPodcasts(&podcasts);
        podcasts.setGrown(true);
        podcasts.open(feed);
        QTRY_COMPARE(podcasts.episodes(), 1);
        podcasts.keep(feed, true);
        app.radio->playEpisode(0);
        QCOMPARE(app.radio->lately().size(), 1);
        QCOMPARE(app.radio->shows().size(), 1);
        app.radio->deck()->stop();
        podcasts.setGrown(false);
        QCOMPARE(app.radio->lately().size(), 0);
        QCOMPARE(app.radio->shows().size(), 0);
        app.radio->playAgain(feed + u"\n1"_s);
        app.radio->playEpisode(0);
        QCOMPARE(app.radio->deck()->state(), Deck::Nothing);
    }
    void aCoverFromTheInternetIsKept()
    {
        Maker maker;
        QFile picture(made(u"cover.jpg"_s));
        QVERIFY(picture.open(QIODevice::ReadOnly));
        maker.cover = picture.readAll();
        const std::atomic_bool unwanted = false;
        // As when the app is opened twice, and nobody looks for music.
        for (int i = 0; i < 2; ++i) {
            App app = begin();
            app.covers->setWay(maker.way());
            QImage image;
            std::unique_ptr<QThread> other(QThread::create([&] { image = app.covers->open(Podcasts::coverOf(u"https://img.example.com/c.jpg"_s), {200, 200}, unwanted); }));
            other->start();
            QTRY_VERIFY(other->isFinished());
            QVERIFY(!image.isNull());
            QCOMPARE(maker.asked.size(), 1);
            QVERIFY(app.covers->open(Podcasts::coverOf(u"https://192.168.1.1/c.jpg"_s), {200, 200}, unwanted).isNull());
        }
    }
    void anEpisodeGoesOnWhereItStopped()
    {
        Maker maker;
        QFile mp3(made(u"episode.mp3"_s));
        QVERIFY(mp3.open(QIODevice::ReadOnly));
        maker.sound = mp3.readAll();
        maker.feed = "<rss><channel><title>Harbour Morning</title><item><title>Fog</title><guid>1</guid><enclosure type=\"audio/mpeg\" url=\"https://sound.example.com/1.mp3\"/></item></channel></rss>";
        const QString feed = u"https://feeds.example.com/feed"_s, id = feed + u"\n1"_s;
        {
            App app = begin();
            Podcasts podcasts(app.radio->kept(), app.radio->marks(), at(u"cache"_s), u"https://lists.example.com/list"_s, u"en"_s, maker.way());
            app.radio->setPodcasts(&podcasts);
            Deck &deck = *app.radio->deck();
            QSignalSpy failed(&deck, &Deck::failed);
            podcasts.open(feed);
            QTRY_COMPARE(podcasts.episodes(), 1);
            app.radio->playEpisode(0);
            QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
            QTRY_COMPARE(deck.length(), 600);
            // The remote's "next" and "previous" move about in it.
            deck.step(1);
            QTRY_VERIFY(deck.place() >= 31);
            deck.previous();
            QTRY_VERIFY(deck.place() >= 16 && deck.place() < 25);
            deck.seek(300);
            QTRY_VERIFY(deck.place() >= 301);
            deck.pause(true);
            const int place = deck.place();
            QCOMPARE(app.radio->marks()->of(id).at, place);
            // Something else in between, and then from the first page.
            deck.stop();
            app.radio->playAgain(id);
            QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
            QTRY_VERIFY(deck.place() > place - 3 && deck.place() < place + 20);
            deck.stop();

            // The line breaks for good, far from the end. That is not the end.
            maker.most = 1'600'000; // 400 of the 600 seconds
            app.radio->playEpisode(0);
            QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
            deck.seek(394);
            QTRY_VERIFY(deck.place() >= 395);
            maker.on = false;
            for (const auto lines = maker.lines; QTcpSocket *line : lines)
                line->abort();
            QTRY_VERIFY_WITH_TIMEOUT(failed.size() || deck.state() == Deck::Nothing, 40000);
            QCOMPARE(failed.size(), 1);
            QCOMPARE(deck.state(), Deck::Paused);
            QVERIFY(!app.radio->marks()->of(id).done);
            QVERIFY(app.radio->marks()->of(id).at >= 394);
            // And back. OK goes on from there.
            maker.on = true;
            maker.most = 0;
            deck.pause(false);
            QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Playing, 20000);
            QTRY_VERIFY(deck.place() >= 394);
            // To its end
            QTRY_COMPARE(deck.length(), 600);
            deck.seek(597);
            QTRY_COMPARE_WITH_TIMEOUT(deck.state(), Deck::Nothing, 20000);
            QVERIFY(app.radio->marks()->of(id).done);
        }
        App again = begin();
        QCOMPARE(again.radio->lately().size(), 1);
        QCOMPARE(again.radio->lately()[0].toMap()[u"name"_s].toString(), u"Fog"_s);
        QVERIFY(again.radio->marks()->of(id).done);
    }
    void songsAreFoundWithTheirCovers()
    {
        QVERIFY(put(u"walk2.mp3"_s, u"Music/x/2.mp3"_s));
        QVERIFY(put(u"walk1.mp3"_s, u"Music/x/1.mp3"_s));
        QVERIFY(put(u"long.ogg"_s, u"Music/Blue Kitchen/03 Stove.ogg"_s));
        QVERIFY(put(u"cover.jpg"_s, u"Music/Blue Kitchen/Cover.jpg"_s));
        QVERIFY(put(u"broken.mp3"_s, u"Downloads/Odd one.mp3"_s));
        QVERIFY(put(u"short.mp3"_s, u"Music/.hidden/no.mp3"_s));
        {
            App app = begin();
            QVERIFY(!app.library->any()); // Not before it is opened.
            app.library->open();
            QTRY_VERIFY_WITH_TIMEOUT(!app.library->looking(), 20000);
            QCOMPARE(names(*app.library), (QStringList{"Blue Kitchen", "Evening Walk", "Single songs"}));
            const QVariantMap walk = app.library->album(app.library->at(1)[u"id"_s].toString());
            QCOMPARE(walk[u"by"_s], "Tin Lanterns");
            QCOMPARE(walk[u"year"_s], "1998");
            const auto songs = walk[u"songs"_s].toList();
            QCOMPARE(songs.size(), 2);
            QCOMPARE(songs[0].toMap()[u"title"_s], "Part 1");
            QCOMPARE(songs[0].toMap()[u"length"_s], 30);
            const std::atomic_bool unwanted = false;
            QCOMPARE(app.covers->open(walk[u"cover"_s].toString(), {100, 100}, unwanted).pixelColor(50, 50).red() > 200, true);
            QCOMPARE(app.covers->open(app.library->at(0)[u"cover"_s].toString(), {100, 100}, unwanted).pixelColor(50, 50).blue() > 200, true);
            app.library->setSearch(u"part stove"_s);
            QCOMPARE(names(*app.library), QStringList{});
            app.library->setSearch(u"part tin"_s);
            QCOMPARE(names(*app.library), QStringList{"Evening Walk"});
            app.library->setSearch({});
            app.library->setOrder(u"by"_s);
            QCOMPARE(names(*app.library), (QStringList{"Evening Walk", "Blue Kitchen", "Single songs"}));
        }
        // The next time it is there at once.
        App app = begin();
        app.library->open();
        QCOMPARE(names(*app.library), (QStringList{"Evening Walk", "Blue Kitchen", "Single songs"}));
        // And what comes later is seen.
        QTRY_VERIFY_WITH_TIMEOUT(!app.library->looking(), 20000);
        QVERIFY(put(u"short.mp3"_s, u"Music/Moss/1.mp3"_s));
        QTRY_VERIFY_WITH_TIMEOUT(names(*app.library).contains(u"Moss"_s), 20000);
        app.library->setPlace(u"device"_s, false);
        QCOMPARE(app.library->count(), 0);
        QVERIFY(QDir(at(u"cache"_s)).entryList({u"*.songs"_s}).isEmpty());
    }

    void anAlbumIsKeptAsPlayedLately()
    {
        for (const char *name : {"1", "2"})
            QVERIFY(put(u"walk%1.mp3"_s.arg(QLatin1StringView(name)), u"Music/x/%1.mp3"_s.arg(QLatin1StringView(name))));
        QVERIFY(put(u"long.ogg"_s, u"Music/Moss/1.ogg"_s));
        QString id;
        {
            App app = begin();
            app.library->open();
            QTRY_VERIFY_WITH_TIMEOUT(!app.library->looking(), 20000);
            id = app.library->at(0)[u"id"_s].toString();
            // All of them mixed is no album.
            app.radio->playAlbum({}, 0, true);
            QTRY_COMPARE_WITH_TIMEOUT(app.radio->deck()->count(), 3, 20000);
            QVERIFY(app.radio->lately().isEmpty());
            app.radio->playAlbum(id, 1);
            QTRY_COMPARE_WITH_TIMEOUT(app.radio->now()[u"state"_s], "playing", 20000);
            QCOMPARE(app.radio->now()[u"name"_s], "Part 2");
            QCOMPARE(app.radio->now()[u"id"_s], app.library->album(id)[u"songs"_s].toList()[1].toMap()[u"id"_s]);
            QCOMPARE(app.radio->now()[u"next"_s], false);
        }
        // Chosen before anybody opened the music.
        App app = begin();
        QCOMPARE(app.radio->lately().size(), 1);
        QCOMPARE(app.radio->lately()[0].toMap()[u"name"_s], "Evening Walk");
        QFile::remove(QDir(at(u"cache"_s)).filePath(QDir(at(u"cache"_s)).entryList({u"*.songs"_s}).value(0)));
        app.radio->playAlbum(id);
        QCOMPARE(app.radio->now()[u"state"_s], "opening");
        QCOMPARE(app.radio->now()[u"name"_s], "Evening Walk");
        QTRY_COMPARE_WITH_TIMEOUT(app.radio->now()[u"state"_s], "playing", 20000);
        QCOMPARE(app.radio->now()[u"name"_s], "Part 1");
    }
    void playlistsAreFilesThatOthersCanRead()
    {
        for (const char *name : {"1", "2"})
            QVERIFY(put(u"walk%1.mp3"_s.arg(QLatin1StringView(name)), u"Music/x/%1.mp3"_s.arg(QLatin1StringView(name))));
        QVERIFY(put(u"short.mp3"_s, u"stick/#1 100%.mp3"_s));
        const auto text = [&](const QString &name) { QFile file(at(u"Music/Playlists/"_s + name + u".m3u8"_s)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("none"); };
        const auto write = [&](const QString &name, const QByteArray &what) { QFile file(at(u"Music/Playlists/"_s + name + u".m3u8"_s)); return file.open(QIODevice::WriteOnly) && file.write(what) == what.size(); };
        App app = begin();
        Playlists &lists = *app.playlists;
        app.library->open();
        app.library->setDrives({Drive{.id = u"/stick"_s, .name = u"Blue stick"_s, .path = at(u"stick"_s)}});
        QTRY_VERIFY_WITH_TIMEOUT(app.library->count() == 2 && !app.library->looking(), 20000);
        QVERIFY(!QFileInfo::exists(at(u"Music/Playlists"_s))); // Not before there is one.
        QStringList albums;
        for (int i = 0; i < 2; ++i)
            albums << app.library->at(i)[u"id"_s].toString();
        const int walk = app.library->at(0)[u"name"_s] == "Evening Walk" ? 0 : 1;
        const QStringList both = lists.songsOfAlbum(albums[walk]), one = lists.songsOfAlbum(albums[1 - walk]);
        QCOMPARE(both.size(), 2);
        QCOMPARE(one.size(), 1);
        // A name that is none of a file.
        QCOMPARE(lists.make(u" ../Sunday /  slow "_s, both), "-Sunday - slow");
        QCOMPARE(lists.make(u"..."_s), "");
        QCOMPARE(lists.make(u"Sunday"_s, both), "Sunday");
        QCOMPARE(lists.make(u"Sunday"_s), "Sunday 2");
        QCOMPARE(text(u"Sunday"_s), "#EXTM3U\n#EXTINF:30,Tin Lanterns - Part 1\n../x/1.mp3\n#EXTINF:30,Tin Lanterns - Part 2\n../x/2.mp3\n");
        // What it has already does not come twice.
        QCOMPARE(lists.add(u"Sunday"_s, both + one), 1);
        QCOMPARE(lists.add(u"Sunday"_s, one), 0);
        QCOMPARE(lists.add(u"Nowhere"_s, one), -1);
        QCOMPARE(lists.add(u"../x/Sunday"_s, one), -1);
        const QString third = at(u"stick/#1 100%.mp3"_s);
        QVERIFY(text(u"Sunday"_s).endsWith(third.toUtf8() + '\n'));
        QVERIFY(lists.move(u"Sunday"_s, 2, 0, third));
        // The file changed meanwhile, and another song is there.
        QVERIFY(!lists.move(u"Sunday"_s, 2, 0, third));
        QVERIFY(!lists.take(u"Sunday"_s, 1, third));
        QVERIFY(lists.take(u"Sunday"_s, 1, u"../x/1.mp3"_s));
        const auto lines = [&](const QString &name) { QStringList all; for (const QVariant &song : lists.list(name)[u"songs"_s].toList()) all << song.toMap()[u"line"_s].toString(); return all; };
        QCOMPARE(lines(u"Sunday"_s), (QStringList{third, u"../x/2.mp3"_s}));
        // From another program, with what this one knows nothing of. That stays.
        QVERIFY(write(u"Other"_s, "../gone.mp3\n"));
        QTRY_COMPARE_WITH_TIMEOUT(lines(u"Other"_s).size(), 1, 5000);
        // Written over in its place, which the folder says nothing about.
        QVERIFY(write(u"Other"_s, "\xef\xbb\xbf#EXTM3U\r\n#PLAYLIST:Other\r\n#EXTINF:30,Gone away\r\n../gone.mp3\r\n\r\n../x/2.mp3\r\nhttps://example.org/radio\r\n" + QUrl::fromLocalFile(at(u"Music/x/1.mp3"_s)).toEncoded(QUrl::FullyDecoded) + "\r\n#the end\r\n"));
        QTRY_COMPARE_WITH_TIMEOUT(lists.list(u"Other"_s)[u"songs"_s].toList().size(), 4, 5000);
        const auto songs = lists.list(u"Other"_s)[u"songs"_s].toList();
        QStringList seen;
        for (const QVariant &song : songs)
            seen << song.toMap()[u"title"_s].toString() + (song.toMap()[u"there"_s].toBool() ? u"+"_s : u"-"_s);
        QCOMPARE(seen.size(), 4);
        QCOMPARE(seen.mid(0, 2), (QStringList{"Gone away-", "Part 2+"}));
        QCOMPARE(seen[3], "Part 1+");
        QVERIFY(seen[2].endsWith(u'-')); // No way to the internet.
        QVERIFY(lists.take(u"Other"_s, 1, u"../x/2.mp3"_s));
        QCOMPARE(text(u"Other"_s), "#EXTM3U\n#PLAYLIST:Other\n#EXTINF:30,Gone away\n../gone.mp3\nhttps://example.org/radio\n" + QUrl::fromLocalFile(at(u"Music/x/1.mp3"_s)).toEncoded(QUrl::FullyDecoded) + "\n#the end\n");
        QVERIFY(write(u"Other"_s, "../x/1.mp3\n"));
        QTRY_COMPARE_WITH_TIMEOUT(lines(u"Other"_s), QStringList{u"../x/1.mp3"_s}, 5000);
        // Names as older programs write them come through, and so does what is about the whole list when its first song goes.
        QVERIFY(write(u"Old"_s, "#EXTM3U\n#PLAYLIST:Mine\n#EXTINF:1,One\n../x/1.mp3\n../Bj\xc3\xb6rn/1.mp3\n../Caf\xe9/1.mp3"));
        const QString wide = u"#EXTM3U\r\n../x/1.mp3\r\n../Caf\u00e9/2.mp3\r\n"_s;
        QVERIFY(write(u"Wide"_s, "\xff\xfe" + QByteArray(reinterpret_cast<const char *>(wide.utf16()), wide.size() * 2)));
        QVERIFY(write(u"../Playlists/Loud.M3U8"_s, "../x/1.mp3\n") && QFile::rename(at(u"Music/Playlists/Loud.M3U8.m3u8"_s), at(u"Music/Playlists/Loud.M3U8"_s)));
        lists.look();
        QVERIFY(lists.take(u"Old"_s, 0, u"../x/1.mp3"_s));
        QCOMPARE(text(u"Old"_s), "#EXTM3U\n#PLAYLIST:Mine\n../Bj\xc3\xb6rn/1.mp3\n../Caf\xc3\xa9/1.mp3\n");
        // Also when it was empty for a while.
        QCOMPARE(Playlists::read("#EXTM3U\n#PLAYLIST:Mine\n").top, QStringList{"#PLAYLIST:Mine"});
        QVERIFY(lists.take(u"Wide"_s, 0, u"../x/1.mp3"_s));
        QCOMPARE(text(u"Wide"_s), "#EXTM3U\n../Caf\xc3\xa9/2.mp3\n");
        QVERIFY(lists.list(u"Loud"_s).isEmpty()); // It would be looked for under another name.
        // Songs that went away while somebody chose.
        QSignalSpy away(&lists, &Playlists::notThere);
        QCOMPARE(lists.add(u"Old"_s, {u"device\n/nowhere.mp3"_s}), -1);
        QCOMPARE(lists.make(u"Empty"_s, {u"device\n/nowhere.mp3"_s}), "");
        QCOMPARE(text(u"Empty"_s), "none");
        QCOMPARE(away.size(), 2);
        // No list that somebody has already is written over.
        QCOMPARE(lists.rename(u"Other"_s, u"Sunday"_s), "Sunday 3");
        QCOMPARE(lines(u"Sunday"_s).size(), 2);
        QVERIFY(lists.remove(u"Sunday 3"_s));
        QCOMPARE(text(u"Sunday 3"_s), "none");
        QVERIFY(QDir(at(u""_s)).entryList({u".Trash*"_s, u".local"_s}, QDir::AllEntries | QDir::Hidden).size() > 0);
        // None that is too large to be saved whole is shown.
        QVERIFY(write(u"Huge"_s, QByteArray(4'000'001, 'x')));
        QVERIFY(write(u"Many"_s, QByteArray("a\n").repeated(10'001)));
        lists.look();
        QVERIFY(lists.list(u"Huge"_s).isEmpty());
        QVERIFY(lists.list(u"Many"_s).isEmpty());
        // One that cannot be written.
        QSignalSpy told(app.radio.get(), &Radio::told);
        QVERIFY(QDir(at(u"Music/Playlists"_s)).removeRecursively() && write(u"../Playlists"_s, "") == false);
        QFile block(at(u"Music/Playlists"_s));
        QVERIFY(block.open(QIODevice::WriteOnly));
        QCOMPARE(lists.make(u"New"_s), "");
        QCOMPARE(told.size(), 1);
    }
    void aPlaylistPlays()
    {
        for (const char *name : {"1", "2"})
            QVERIFY(put(u"walk%1.mp3"_s.arg(QLatin1StringView(name)), u"Music/x/%1.mp3"_s.arg(QLatin1StringView(name))));
        {
            App app = begin();
            app.library->open();
            QTRY_VERIFY_WITH_TIMEOUT(!app.library->looking(), 20000);
            QDir().mkpath(at(u"Music/Playlists"_s));
            QFile file(at(u"Music/Playlists/Trip.m3u8"_s));
            QVERIFY(file.open(QIODevice::WriteOnly) && file.write("../gone.mp3\n../x/2.mp3\n../gone2.mp3\n../x/1.mp3\n"));
            file.close();
            app.playlists->look();
            // The fourth line is the second song that is there.
            app.radio->playPlaylist(u"Trip"_s, 3);
            QTRY_COMPARE_WITH_TIMEOUT(app.radio->now()[u"state"_s], "playing", 20000);
            QCOMPARE(app.radio->now()[u"name"_s], "Part 1");
            QCOMPARE(app.radio->now()[u"previous"_s], true);
            QCOMPARE(app.radio->deck()->count(), 2);
            QCOMPARE(app.playlists->rename(u"Trip"_s, u"Long trip"_s), "Long trip");
        }
        // Later, from what was played lately, before anybody opened the music.
        App app = begin();
        QCOMPARE(app.radio->lately().size(), 1);
        const QVariantMap last = app.radio->lately()[0].toMap();
        QCOMPARE(last[u"kind"_s], "playlist");
        QCOMPARE(last[u"id"_s], "Long trip");
        QVERIFY(!last[u"cover"_s].toString().isEmpty());
        QFile::remove(QDir(at(u"cache"_s)).filePath(QDir(at(u"cache"_s)).entryList({u"*.songs"_s}).value(0)));
        app.radio->playPlaylist(last[u"id"_s].toString());
        QTRY_COMPARE_WITH_TIMEOUT(app.radio->now()[u"state"_s], "playing", 20000);
        QVERIFY(!app.radio->lately()[0].toMap()[u"cover"_s].toString().isEmpty());
        QVERIFY(app.radio->now()[u"id"_s].toString().endsWith("x/2.mp3"_L1));
        // One of its songs is on a stick that is only being looked at.
        QVERIFY(put(u"short.mp3"_s, u"stick/first.mp3"_s));
        QTRY_VERIFY_WITH_TIMEOUT(!app.library->looking(), 20000);
        QFile both(at(u"Music/Playlists/Both.m3u8"_s));
        QVERIFY(both.open(QIODevice::WriteOnly) && both.write("../../stick/first.mp3\n../x/1.mp3\n"));
        both.close();
        app.playlists->look();
        app.library->setDrives({Drive{.id = u"/stick"_s, .name = u"Blue stick"_s, .path = at(u"stick"_s)}});
        QVERIFY(app.library->looking());
        app.radio->playPlaylist(u"Both"_s);
        QTRY_VERIFY_WITH_TIMEOUT(app.radio->now()[u"id"_s].toString().endsWith("stick/first.mp3"_L1), 5000);
        QCOMPARE(app.radio->deck()->count(), 2);
        QVERIFY(app.playlists->remove(u"Long trip"_s));
        QCOMPARE(app.radio->lately().size(), 1);
        QCOMPARE(app.radio->lately()[0].toMap()[u"id"_s], "Both");
    }
    void aStickIsTakenOut()
    {
        QVERIFY(put(u"walk1.mp3"_s, u"stick/1.mp3"_s));
        QVERIFY(put(u"cover.jpg"_s, u"stick/cover.jpg"_s));
        App app = begin();
        app.library->open();
        app.library->setDrives({Drive{.id = u"/stick"_s, .name = u"Blue stick"_s, .path = at(u"stick"_s)}});
        QTRY_COMPARE_WITH_TIMEOUT(names(*app.library), QStringList{"Evening Walk"}, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(!app.library->looking(), 20000);
        app.radio->playAlbum(app.library->at(0)[u"id"_s].toString());
        QTRY_COMPARE_WITH_TIMEOUT(app.radio->now()[u"state"_s], "playing", 20000);
        QSignalSpy told(app.library.get(), &Library::told);
        app.library->setDrives({});
        QCOMPARE(app.radio->now()[u"state"_s], "");
        QCOMPARE(told.size(), 1);
        QCOMPARE(app.library->count(), 0);
        // What is on somebody's stick leaves no list and no picture behind.
        QVERIFY(QDir(at(u"cache/covers"_s)).entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
        QCOMPARE(QDir(at(u"cache"_s)).entryList({u"*.songs"_s}).size() <= 1, true);
    }

    /// A country with few stations of a kind: they are there before those of the world are.
    void nobodyWaitsForTheWorld()
    {
        Browser browser;
        browser.answer = R"([{"stationuuid":"a","name":"Harbour","url_resolved":"http://radio.invalid/a","countrycode":"CA","tags":"jazz","clickcount":1}])";
        browser.ignores = u"tag="_s;
        App app = begin(browser.address());
        app.radio->setKind(u"jazz"_s);
        QTRY_VERIFY_WITH_TIMEOUT(!browser.asked.filter(u"tag=jazz"_s).isEmpty(), 9000);
        QVERIFY(!app.radio->looking());
        QCOMPARE(app.radio->list().size(), 1);
    }

    /// With an old list two are asked at once: about the country and about the world. One of them may not answer.
    void whatIsShownStaysWhenOneIsSilent()
    {
        Browser browser;
        browser.answer = R"([{"stationuuid":"a","name":"Harbour","url_resolved":"http://radio.invalid/a","countrycode":"CA","tags":"jazz","clickcount":1}])";
        browser.world = R"([{"stationuuid":"b","name":"Lighthouse","url_resolved":"http://radio.invalid/b","countrycode":"NO","tags":"jazz","clickcount":1}])";
        App app = begin(browser.address());
        app.radio->setKind(u"jazz"_s);
        QTRY_COMPARE_WITH_TIMEOUT(app.radio->list().size(), 2, 9000);
        app.finder->patience = 0;
        // Only the world answers.
        browser.drops = u"countrycode="_s;
        QSignalSpy failed(app.finder.get(), &Finder::unanswered);
        app.radio->look();
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 9000);
        QTRY_COMPARE_WITH_TIMEOUT(app.radio->list().size(), 2, 9000);
        QVERIFY(!app.radio->silent());
        // Nobody does.
        browser.drops = u"/json/"_s;
        app.radio->look();
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 3, 9000);
        QCOMPARE(app.radio->list().size(), 1);
        QVERIFY(app.radio->silent());
        // Only the country, whose old list is there anyway. Started anew, as Qt now and then gives a new question to a
        // connection that has just broken off, and then the country would not answer either.
        browser.drops = u"tag="_s;
        browser.asked.clear();
        App next = begin(browser.address());
        next.finder->patience = 0;
        QSignalSpy unanswered(next.finder.get(), &Finder::unanswered);
        next.radio->setKind(u"jazz"_s);
        QTRY_COMPARE_WITH_TIMEOUT(unanswered.size(), 1, 9000);
        QTRY_VERIFY_WITH_TIMEOUT(!browser.asked.filter(u"countrycode="_s).isEmpty(), 9000);
        QCOMPARE(next.radio->list().size(), 1);
        QVERIFY(next.radio->silent());
    }

    void aStationThatMovedIsFound()
    {
        const auto listed = [](const QString &address) {
            return QJsonDocument(QJsonArray{QJsonObject{{u"stationuuid"_s, u"a"_s}, {u"name"_s, u"Harbour"_s}, {u"url_resolved"_s, address}, {u"countrycode"_s, u"CA"_s}}}).toJson();
        };
        Browser browser;
        browser.answer = listed(u"http://radio.invalid/old"_s);
        App app = begin(browser.address());
        QSignalSpy told(app.radio.get(), &Radio::told);
        app.radio->look();
        QTRY_VERIFY(!app.radio->looking());
        QCOMPARE(app.radio->list().size(), 1);
        app.radio->keep(u"a"_s, true);
        browser.answer = listed(u"http://radio.invalid/new"_s);
        app.radio->playStation(u"a"_s, u"list"_s);
        // It does not answer, is looked up by its number, and does not answer there either.
        QTRY_COMPARE_WITH_TIMEOUT(told.size(), 1, 60000);
        QVERIFY(browser.asked.contains(u"/json/stations/byuuid/a"_s));
        QCOMPARE(app.radio->deck()->track().address, "http://radio.invalid/new");
        QCOMPARE(app.radio->now()[u"state"_s], "paused");
        QFile kept(at(u"data/kept.json"_s));
        QVERIFY(kept.open(QIODevice::ReadOnly));
        const QByteArray text = kept.readAll();
        QVERIFY(text.contains("/new"));
        QVERIFY(!text.contains("/old"));
        // Nobody asked for the count.
        QVERIFY(browser.asked.filter(u"/json/url/"_s).isEmpty());
        app.radio->setCounts(true);
        app.radio->deck()->stop();
        app.radio->playStation(u"a"_s, u"own"_s);
        QTRY_COMPARE(browser.asked.filter(u"/json/url/a"_s).size(), 1);
    }
    void theRestOfTheSystemCanStopIt()
    {
        QVERIFY(put(u"long.ogg"_s, u"Music/Moss/1.ogg"_s));
        App app = begin();
        new RemoteApp(app.radio.get());
        new RemotePlayer(app.radio.get());
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerObject(u"/org/mpris/MediaPlayer2"_s, app.radio.get()));
        // As the home screen, over a line of its own.
        const auto ask = [&](const QStringList &what) {
            QProcess other;
            other.start(u"dbus-send"_s, QStringList{u"--session"_s, u"--print-reply"_s, u"--dest="_s + bus.baseService(), u"/org/mpris/MediaPlayer2"_s} + what);
            QEventLoop wait;
            connect(&other, &QProcess::finished, &wait, &QEventLoop::quit);
            wait.exec();
            return QString::fromUtf8(other.readAllStandardOutput() + other.readAllStandardError());
        };
        const QStringList status{u"org.freedesktop.DBus.Properties.Get"_s, u"string:org.mpris.MediaPlayer2.Player"_s, u"string:PlaybackStatus"_s};
        QVERIFY(ask(status).contains(u"Stopped"_s));
        app.library->open();
        QTRY_VERIFY_WITH_TIMEOUT(!app.library->looking() && app.library->count() == 1, 20000);
        app.radio->playAlbum(app.library->at(0)[u"id"_s].toString());
        QTRY_COMPARE_WITH_TIMEOUT(app.radio->now()[u"state"_s], "playing", 20000);
        const QString all = ask({u"org.freedesktop.DBus.Properties.GetAll"_s, u"string:org.mpris.MediaPlayer2.Player"_s});
        QVERIFY2(all.contains(u"Playing"_s) && all.contains(u"xesam:title"_s), qPrintable(all));
        ask({u"org.mpris.MediaPlayer2.Player.Pause"_s});
        QCOMPARE(app.radio->now()[u"state"_s], "paused");
        QVERIFY(ask(status).contains(u"Paused"_s));
        // Put away and paused, it ends after a while. Not while it plays.
        QSignalSpy done(app.radio.get(), &Radio::done);
        app.radio->patience = 300;
        app.radio->toggle();
        app.radio->setHidden(true);
        QTest::qWait(900); // That nothing happens needs time to pass.
        QCOMPARE(done.size(), 0);
        app.radio->toggle();
        QTRY_COMPARE(done.size(), 1);
        app.radio->setHidden(false);
    }
};
QTEST_MAIN(PlayTest)
#include "play.moc"
