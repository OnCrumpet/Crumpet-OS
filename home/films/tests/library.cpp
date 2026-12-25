// The app without its screens: real folders, and films that ffmpeg makes.
#include "../src/covers.h"
#include "../src/library.h"
#include "../src/share.h"
#include "../../files/src/network.h"
#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDir>
#include <QDirIterator>
#include <QImage>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QUrl>

using namespace Qt::StringLiterals;

/// In the place of KDE's kio-fuse: says where the shared folder is shown.
class Fuse : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.KIOFuse.VFS")
public:
    QString shown;
    bool slow = false;
    int asked = 0;
public Q_SLOTS:
    QString mountUrl(const QString &)
    {
        ++asked;
        if (slow) {
            setDelayedReply(true);
            QTimer::singleShot(400, this, [bus = connection(), answer = message().createReply(shown)] { bus.send(answer); });
        }
        return shown;
    }
};

class LibraryTest : public QObject
{
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_home;
    std::unique_ptr<Covers> m_covers;
    std::unique_ptr<Library> m_library;
    QString at(const QString &path) const { return m_home->filePath(path); }
    bool make(const QString &path, const QByteArray &text = QByteArray(5000, 'x')) const
    {
        QDir().mkpath(QFileInfo(at(path)).path());
        QFile file(at(path));
        return file.open(QIODevice::WriteOnly) && file.write(text) == text.size();
    }
    bool paint(const QString &path, Qt::GlobalColor colour) const
    {
        QDir().mkpath(QFileInfo(at(path)).path());
        QImage image(400, 600, QImage::Format_RGB32);
        image.fill(colour);
        return image.save(at(path));
    }
    /// As Crumpet Files writes them down. A folder of this device stands in for one of another computer.
    bool share(const QStringList &addresses) const
    {
        QFile::remove(at(".config/crumpet-files.conf"));
        QSettings files(at(".config/crumpet-files.conf"), QSettings::IniFormat);
        files.setValue("network/folders", addresses);
        files.sync();
        return files.status() == QSettings::NoError;
    }
    QVariantMap placeCalled(const QString &id) const
    {
        for (const QVariant &one : m_library->places())
            if (one.toMap()[u"id"_s].toString() == id)
                return one.toMap();
        return {};
    }
    int keptPictures() const
    {
        int all = 0;
        for (QDirIterator files(at("cache/covers"), QDir::Files, QDirIterator::Subdirectories); files.hasNext(); files.next())
            ++all;
        return all;
    }
    int keptLists() const { return int(QDir(at("cache")).entryList({"*.found"}).size()); }
    Fuse m_fuse;
    void begin()
    {
        m_library.reset();
        m_covers = std::make_unique<Covers>(at("cache/covers"));
        m_library = std::make_unique<Library>(m_covers.get(), at("data"), at("cache"));
    }
    bool ready() { return QTest::qWaitFor([this] { return !m_library->looking(); }, 20000); }
    QString idOf(const QString &name) const
    {
        for (int i = 0; i < m_library->count(); ++i)
            if (m_library->at(i)[u"name"_s].toString() == name)
                return m_library->at(i)[u"id"_s].toString();
        return {};
    }
    QStringList names() const
    {
        QStringList all;
        for (int i = 0; i < m_library->count(); ++i)
            all << m_library->at(i)[u"name"_s].toString();
        return all;
    }
    /// The colour in the middle of the picture of a film, as the screen gets it.
    QColor colourOf(const QString &name)
    {
        const QString picture = m_library->title(idOf(name))[u"picture"_s].toString();
        const QImage image = m_covers->open(picture, {200, 300}, false);
        return image.isNull() ? QColor() : image.pixelColor(image.width() / 2, image.height() / 2);
    }
private Q_SLOTS:
    void initTestCase()
    {
        // A connection of its own: what goes to the same one is answered at once, as if nothing took time.
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "fuse");
        QVERIFY(bus.registerObject("/org/kde/KIOFuse", &m_fuse, QDBusConnection::ExportAllSlots) && bus.registerService("org.kde.KIOFuse"));
    }
    void init()
    {
        m_home = std::make_unique<QTemporaryDir>();
        qputenv("HOME", QFile::encodeName(m_home->path()));
        for (const char *name : {"XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME"})
            qunsetenv(name);
        QVERIFY(QDir().mkpath(at("Videos")) && QDir().mkpath(at(".config")));
    }
    void cleanup()
    {
        m_library.reset();
        m_covers.reset();
    }
    void filmsAreFoundAndNewOnesToo()
    {
        QVERIFY(make("Videos/The General (1926).mkv") && make("Videos/Nosferatu (1922).mkv") && make("Videos/Harbour Street/S01E01.mkv") && make("Downloads/Metropolis (1927).mkv") && make("Pictures/No.mkv"));
        begin();
        QVERIFY(ready());
        // "The" does not count.
        QCOMPARE(names(), (QStringList{"The General", "Harbour Street", "Metropolis", "Nosferatu"}));
        QVERIFY(m_library->both());
        m_library->setKind("series");
        QCOMPARE(names(), QStringList{"Harbour Street"});
        m_library->setKind("all");
        m_library->setOrder("year");
        QCOMPARE(names().first(), "Metropolis");
        m_library->setSearch("nosf");
        QCOMPARE(names(), QStringList{"Nosferatu"});
        m_library->setSearch({});
        QVERIFY(make("Videos/Faust (1926).mkv"));
        QTRY_COMPARE_WITH_TIMEOUT(m_library->count(), 5, 20000);
        QVERIFY(QFile::remove(at("Videos/Faust (1926).mkv")));
        QTRY_COMPARE_WITH_TIMEOUT(m_library->count(), 4, 20000);
        m_library->setPlace("device", false);
        QCOMPARE(m_library->count(), 0);
        m_library->setPlace("device", true);
        QTRY_COMPARE_WITH_TIMEOUT(m_library->count(), 4, 20000);
    }
    void oneGoesOnWhereOneStopped()
    {
        QVERIFY(make("Videos/Nosferatu (1922).mkv") && make("Videos/The General (1926).mkv"));
        begin();
        QVERIFY(ready());
        QSignalSpy start(m_library.get(), &Library::start), back(m_library.get(), &Library::back);
        const QString id = idOf("Nosferatu");
        m_library->play(id, 0, false);
        QCOMPARE(start.size(), 1);
        QCOMPARE(start[0][0].toString(), at("Videos/Nosferatu (1922).mkv"));
        QCOMPARE(start[0][2].toLongLong(), 0);
        m_library->play(id, 0, false); // It plays already.
        QCOMPARE(start.size(), 1);
        m_library->reached(2'000'000, 5'000'000);
        m_library->ended("back");
        QCOMPARE(back.size(), 1);
        QCOMPARE(m_library->property("going").toList().size(), 1);
        // On the disk already, as somebody may pull the plug.
        QFile kept(at("data/seen.conf"));
        QVERIFY(kept.open(QIODevice::ReadOnly) && kept.readAll().contains("2000000"));

        begin(); // Also after the app was closed
        QVERIFY(ready());
        QSignalSpy again(m_library.get(), &Library::start);
        QCOMPARE(m_library->title(id)[u"pieces"_s].toList()[0].toMap()[u"at"_s].toString(), "33:20");
        m_library->play(id, 0, false);
        QCOMPARE(again[0][2].toLongLong(), 1'995'000);
        m_library->ended("back");
        m_library->play(id, 0, true);
        QCOMPARE(again[1][2].toLongLong(), 0);
        m_library->reached(5'000'000, 5'000'000);
        m_library->ended("end");
        QVERIFY(m_library->title(id)[u"whole"_s].toBool());
        QVERIFY(m_library->property("going").toList().isEmpty());
        m_library->setKind("new");
        QCOMPARE(names(), QStringList{"The General"});
        m_library->setSeen(id, -1, false);
        QCOMPARE(m_library->count(), 2);
    }
    void aSeriesGoesOnWithTheNextOne()
    {
        QVERIFY(make("Videos/Harbour Street/S01E01.mkv") && make("Videos/Harbour Street/S01E02.mkv") && make("Videos/Harbour Street/S02E01.mkv"));
        begin();
        QVERIFY(ready());
        QSignalSpy start(m_library.get(), &Library::start), back(m_library.get(), &Library::back);
        const QString id = idOf("Harbour Street");
        m_library->play(id, 0, false);
        m_library->reached(1'000'000, 1'000'000);
        m_library->ended("end");
        QCOMPARE(back[0][1].toInt(), 1);
        QCOMPARE(m_library->title(id)[u"next"_s].toInt(), 1);
        // It is not half seen, but it is what one goes on with.
        QCOMPARE(m_library->property("going").toList().size(), 1);
        m_library->play(id, 1, false);
        m_library->ended("next");
        QCOMPARE(start.size(), 3);
        QCOMPARE(start[2][0].toString(), at("Videos/Harbour Street/S02E01.mkv"));
        // The player is told where there is something to go to.
        QCOMPARE(start[0][3].toString(), "next");
        QCOMPARE(start[1][3].toString(), "both");
        QCOMPARE(start[2][3].toString(), "previous");
        m_library->ended("failed");
        QCOMPARE(back.last()[1].toInt(), 2);
    }
    void aFilmInTwoPiecesIsPlayedAsOne()
    {
        QVERIFY(make("Videos/Metropolis (1927)/Metropolis cd1.avi") && make("Videos/Metropolis (1927)/Metropolis cd2.avi"));
        begin();
        QVERIFY(ready());
        QSignalSpy start(m_library.get(), &Library::start), back(m_library.get(), &Library::back);
        const QString id = idOf("Metropolis");
        m_library->play(id, 0, false);
        m_library->reached(3'000'000, 3'000'000);
        m_library->ended("end");
        QCOMPARE(start.size(), 2);
        QVERIFY(start[1][0].toString().endsWith("cd2.avi"));
        QCOMPARE(start[1][3].toString(), "none");
        QVERIFY(back.isEmpty());
        m_library->reached(1'000'000, 3'000'000);
        m_library->ended("back");
        QVERIFY(!m_library->title(id)[u"whole"_s].toBool());
        m_library->play(id, 0, false);
        QVERIFY(start[2][0].toString().endsWith("cd2.avi"));
        QCOMPARE(start[2][2].toLongLong(), 995'000);
        m_library->reached(3'000'000, 3'000'000);
        m_library->ended("end");
        QVERIFY(m_library->title(id)[u"whole"_s].toBool());
    }
    void oneThatIsGoneSaysSo()
    {
        QVERIFY(make("Videos/Metropolis (1927).mkv"));
        begin();
        QVERIFY(ready());
        QSignalSpy start(m_library.get(), &Library::start), back(m_library.get(), &Library::back), told(m_library.get(), &Library::told);
        const QString id = idOf("Metropolis");
        QVERIFY(QFile::remove(at("Videos/Metropolis (1927).mkv")));
        m_library->play(id, 0, false);
        QCOMPARE(start.size(), 0);
        QCOMPARE(told.size(), 1);
        QCOMPARE(back.size(), 1);
    }
    void oneThatFailsSaysWhy()
    {
        QVERIFY(make("Videos/Metropolis (1927).mkv"));
        begin();
        QVERIFY(ready());
        QSignalSpy told(m_library.get(), &Library::told);
        const QString id = idOf("Metropolis");
        m_library->play(id, 0, false);
        m_library->ended("failed");
        m_library->play(id, 0, false);
        QVERIFY(QFile::remove(at("Videos/Metropolis (1927).mkv")));
        m_library->ended("failed");
        QCOMPARE(told.size(), 2);
        QCOMPARE(told[0][0].toString(), "This film cannot be played here.");
        QCOMPARE(told[1][0].toString(), "It is not there any more.");
    }
    void oneThatIsStillBeingCopiedComes()
    {
        QVERIFY(make("Videos/Metropolis (1927).mkv", "x")); // Nothing says so when it grows.
        begin();
        QVERIFY(ready());
        QCOMPARE(m_library->count(), 0);
        QFile file(at("Videos/Metropolis (1927).mkv"));
        QVERIFY(file.open(QIODevice::Append) && file.write(QByteArray(9000, 'x')) == 9000);
        file.close();
        QTRY_COMPARE_WITH_TIMEOUT(m_library->count(), 1, 30000);
    }
    void whatIsKnownStaysWhileItLooksAgain()
    {
        QVERIFY(make("Videos/Metropolis (1927).mkv") && make("Videos/N/Nosferatu (1922).mkv"));
        begin();
        QVERIFY(ready());
        bool less = false;
        scan::soon = 0; // A part of it is told at once, as on a slow disk.
        connect(m_library.get(), &Library::changed, this, [&] { less = less || m_library->count() < 2; });
        QVERIFY(make("Videos/F/Faust (1926).mkv"));
        m_library->again();
        QTRY_COMPARE_WITH_TIMEOUT(m_library->count(), 3, 20000);
        scan::soon = 1500;
        QVERIFY(!less);
    }
    void aStickLeavesNothing()
    {
        QVERIFY(paint("stick/A/poster.png", Qt::green) && make("stick/A/A.mkv"));
        begin();
        const Drive stick{"/stick/sda1", "HOLIDAYS", at("stick")};
        QSignalSpy told(m_library.get(), &Library::told);
        m_library->setDrives({stick});
        QVERIFY(ready());
        QCOMPARE(names(), QStringList{"A"});
        QCOMPARE(colourOf("A"), QColor(Qt::green));
        QCOMPARE(keptPictures(), 0);
        QCOMPARE(keptLists(), 0);
        // Switched off, and taken out. The next one gets the same name, and is another one.
        m_library->setPlace(stick.id, false);
        QCOMPARE(m_library->count(), 0);
        m_library->setDrives({});
        QCOMPARE(told.size(), 1);
        m_library->setDrives({stick});
        QVERIFY(ready());
        QCOMPARE(m_library->count(), 1);
    }
    void aSharedFolderIsShownAlsoWhenItIsAway()
    {
        const QString address = QUrl::fromLocalFile(at("nas/films")).toString();
        QVERIFY(QDir().mkpath(at("nas/films")) && paint("fuse/smb/films/A/poster.png", Qt::green) && make("fuse/smb/films/A/A.mkv") && make("fuse/smb/films/B.mkv") && share({address}));
        QVERIFY(make("bin/fusermount3", "#!/bin/sh\n[ -e \"$HOME/busy\" ] && rm \"$HOME/busy\" && exit 1\necho \"$@\" >> \"$HOME/let-go\"\n") && QFile::setPermissions(at("bin/fusermount3"), QFile::ReadOwner | QFile::ExeOwner | QFile::WriteOwner));
        const QByteArray path = qgetenv("PATH");
        const auto again = qScopeGuard([&] { qputenv("PATH", path); });
        qputenv("PATH", QFile::encodeName(at("bin")) + ':' + path);
        m_fuse.shown = at("fuse/smb/films");
        begin();
        QTRY_COMPARE_WITH_TIMEOUT(m_library->count(), 2, 20000);
        QVERIFY(ready());
        QCOMPARE(placeCalled(address)[u"trouble"_s].toString(), "");
        QCOMPARE(colourOf("A"), QColor(Qt::green));
        QCOMPARE(keptPictures(), 1);
        QCOMPARE(keptLists(), 1);
        QSignalSpy start(m_library.get(), &Library::start), opening(m_library.get(), &Library::opening), told(m_library.get(), &Library::told);
        const QString id = idOf("A");
        // Nothing starts any more after Back, however late the answer comes.
        m_library->play(id, 0, false);
        QCOMPARE(opening.size(), 1);
        const int asked = m_fuse.asked;
        m_library->giveUp();
        m_library->setSearch("nothing");
        QSignalSpy looked(m_library.get(), &Library::freshChanged);
        m_library->again(); // Has its answer after the film has.
        QTRY_VERIFY_WITH_TIMEOUT(m_fuse.asked > asked && looked.size() > 0, 20000);
        QCOMPARE(start.size(), 0);
        m_library->setSearch({});
        m_library->play(idOf("B"), 0, false);
        QTRY_COMPARE_WITH_TIMEOUT(start.size(), 1, 20000);
        QCOMPARE(start[0][0].toString(), at("fuse/smb/films/B.mkv"));
        m_library->ended("back");

        // It goes away in the middle. What was found stays.
        QVERIFY(QDir().rename(at("fuse"), at("away")));
        m_library->again();
        QTRY_VERIFY_WITH_TIMEOUT(!placeCalled(address)[u"trouble"_s].toString().isEmpty(), 20000);
        QCOMPARE(m_library->count(), 2);
        // And it does not answer at all, from the start
        QVERIFY(QDir().rmdir(at("nas/films")));
        begin();
        QCOMPARE(m_library->count(), 2);
        QVERIFY(colourOf("A").green() > 250); // It was kept as JPEG, which changes a colour a little.
        QSignalSpy why(m_library.get(), &Library::told), none(m_library.get(), &Library::start);
        m_library->play(id, 0, false);
        QTRY_COMPARE_WITH_TIMEOUT(why.size(), 1, 20000);
        QCOMPARE(none.size(), 0);

        // Back again, and then taken off in Files while this app is closed, or while it is open
        const bool open = QTest::currentDataTag() == QByteArray("open");
        QVERIFY(QDir().mkpath(at("nas/films")) && QDir().rename(at("away"), at("fuse")));
        m_library->again();
        QTRY_VERIFY_WITH_TIMEOUT(ready() && placeCalled(address)[u"trouble"_s].toString().isEmpty(), 20000);
        QFile::remove(at("let-go"));
        if (!open)
            m_library.reset();
        else
            QVERIFY(make("busy")); // As when something in there is still in use. It is asked again.
        if (open) {
            QSignalSpy plays(m_library.get(), &Library::start);
            m_library->play(idOf("B"), 0, false);
            QTRY_COMPARE_WITH_TIMEOUT(plays.size(), 1, 20000);
        }
        QVERIFY(share({}));
        if (!open)
            begin();
        QTRY_COMPARE_WITH_TIMEOUT(m_library->count(), 0, 20000);
        if (open) { // The film plays on, so nobody is asked to close the folder yet.
            QVERIFY(!QTest::qWaitFor([this] { return !QFile::exists(at("busy")); }, 2500));
            m_library->ended("back");
        }
        QCOMPARE(keptLists(), 0);
        QCOMPARE(keptPictures(), 0);
        // Or KDE would go on showing it to every program, with the password.
        QFile letGo(at("let-go"));
        QTRY_VERIFY_WITH_TIMEOUT(letGo.exists() && letGo.size() > 0, 20000);
        QVERIFY(letGo.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(letGo.readLine().trimmed()), "-u " + at("fuse"));
    }
    void oneThatWasTakenOffIsNotOpenedAnyMore()
    {
        QVERIFY(QDir().mkpath(at("nas/films")));
        const auto network = std::make_unique<Network>();
        auto *share = new Share(network, QUrl::fromLocalFile(at("nas/films")).toString(), nullptr);
        QSignalSpy gone(share, &QObject::destroyed);
        const int asked = m_fuse.asked;
        QStringList trouble;
        share->open([&](const QString &, const QString &why) { trouble << why; });
        share->retire(); // Before it is known whether the folder answers
        QTRY_COMPARE_WITH_TIMEOUT(gone.size(), 1, 20000);
        QCOMPARE(m_fuse.asked, asked);
        // Whoever pressed Play is told something.
        QCOMPARE(trouble, QStringList{"It is not there any more."});
    }
    void oneThatOpensWhileTheAppClosesIsLetGoToo()
    {
        QVERIFY(QDir().mkpath(at("nas/films")) && make("fuse/smb/films/B.mkv") && share({QUrl::fromLocalFile(at("nas/films")).toString()}));
        QVERIFY(make("bin/fusermount3", "#!/bin/sh\necho \"$@\" >> \"$HOME/let-go\"\n") && QFile::setPermissions(at("bin/fusermount3"), QFile::ReadOwner | QFile::ExeOwner | QFile::WriteOwner));
        const QByteArray path = qgetenv("PATH");
        const auto again = qScopeGuard([&] { qputenv("PATH", path); m_fuse.slow = false; });
        qputenv("PATH", QFile::encodeName(at("bin")) + ':' + path);
        m_fuse.shown = at("fuse/smb/films");
        m_fuse.slow = true;
        const int asked = m_fuse.asked;
        begin();
        QTRY_VERIFY_WITH_TIMEOUT(m_fuse.asked > asked, 20000);
        QVERIFY(m_library->looking());
        m_library.reset();
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(at("let-go")), 20000);
    }
    void whatCameLastIsFirst()
    {
        // A copy often keeps the date of the first one.
        QVERIFY(make("Videos/Nosferatu (1922).mkv") && make("Videos/Faust (1926).mkv"));
        for (const auto &[name, year] : {std::pair{"Videos/Nosferatu (1922).mkv", 2010}, std::pair{"Videos/Faust (1926).mkv", 2001}}) {
            QFile file(at(name));
            QVERIFY(file.open(QIODevice::ReadWrite) && file.setFileTime(QDate(year, 1, 1).startOfDay(), QFile::FileModificationTime));
        }
        if (!QFileInfo(at("Videos/Faust (1926).mkv")).birthTime().isValid())
            QSKIP("The disk here does not say when a file was made.");
        begin();
        QVERIFY(ready());
        m_library->setOrder("added");
        QCOMPARE(names(), (QStringList{"Faust", "Nosferatu"}));
    }
    void aSharedFolderIsShownAlsoWhenItIsAway_data()
    {
        QTest::addColumn<int>("nothing");
        QTest::newRow("open") << 0;
        QTest::newRow("closed") << 0;
    }
    void theCoverIsTheOneBesideItOrAPictureOfTheFilm()
    {
        QVERIFY(paint("Videos/A/poster.png", Qt::green) && make("Videos/A/A.mkv"));
        // Red for twenty seconds and black after that: dark where it is looked at first.
        QCOMPARE(QProcess::execute("ffmpeg", {"-v", "error", "-f", "lavfi", "-i", "color=red:s=320x180:d=20:r=5,format=yuv420p", "-f", "lavfi", "-i", "color=black:s=320x180:d=70:r=5,format=yuv420p",
                     "-filter_complex", "concat=n=2", "-c:v", "mpeg4", at("Videos/B.mkv")}), 0);
        QVERIFY(QFile::copy(at("Videos/B.mkv"), at("Videos/D.mkv")) && make("Videos/C.mkv"));
        QFile old(at("Videos/B.mkv"));
        QVERIFY(old.open(QIODevice::ReadWrite) && old.setFileTime(QDateTime::currentDateTime().addDays(-1), QFile::FileModificationTime));
        begin();
        QVERIFY(ready());
        QCOMPARE(colourOf("A"), QColor(Qt::green));
        const QColor red = colourOf("B");
        QVERIFY2(red.red() > 180 && red.green() < 60, qPrintable(red.name()));
        QVERIFY(!colourOf("C").isValid());
        QVERIFY(colourOf("D").isValid()); // Just written, so perhaps not finished: it is not kept.
        // Somebody chose another cover: the one that was kept is not shown any more.
        QVERIFY(paint("Videos/A/poster.png", Qt::blue));
        const QString before = m_library->title(idOf("A"))[u"picture"_s].toString();
        m_library->again();
        QTRY_VERIFY_WITH_TIMEOUT(m_library->title(idOf("A"))[u"picture"_s].toString() != before, 20000);
        QCOMPARE(colourOf("A"), QColor(Qt::blue));
        // Kept, so that it is there without opening the film again. JPEG changes a colour a little.
        QCOMPARE(keptPictures(), 3);
        begin();
        QVERIFY(ready());
        const QString id = m_library->title(idOf("B"))[u"picture"_s].toString();
        QVERIFY(QFile::rename(at("Videos/B.mkv"), at("elsewhere.mkv")));
        QVERIFY(!m_covers->open(id, {200, 300}, false).isNull());
    }
};
QTEST_GUILESS_MAIN(LibraryTest)
#include "library.moc"
