// The app without its screens: real folders, and films that ffmpeg makes.
#include "../src/covers.h"
#include "../src/library.h"
#include <QDir>
#include <QImage>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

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
    void theCoverIsTheOneBesideItOrAPictureOfTheFilm()
    {
        QVERIFY(paint("Videos/A/poster.png", Qt::green) && make("Videos/A/A.mkv"));
        // Red for twenty seconds and black after that: dark where it is looked at first.
        QCOMPARE(QProcess::execute("ffmpeg", {"-v", "error", "-f", "lavfi", "-i", "color=red:s=320x180:d=20:r=5,format=yuv420p", "-f", "lavfi", "-i", "color=black:s=320x180:d=70:r=5,format=yuv420p",
                     "-filter_complex", "concat=n=2", "-c:v", "mpeg4", at("Videos/B.mkv")}), 0);
        QVERIFY(make("Videos/C.mkv"));
        begin();
        QVERIFY(ready());
        QCOMPARE(colourOf("A"), QColor(Qt::green));
        const QColor red = colourOf("B");
        QVERIFY2(red.red() > 180 && red.green() < 60, qPrintable(red.name()));
        QVERIFY(!colourOf("C").isValid());
        // Somebody chose another cover: the one that was kept is not shown any more.
        QVERIFY(paint("Videos/A/poster.png", Qt::blue));
        const QString before = m_library->title(idOf("A"))[u"picture"_s].toString();
        m_library->again();
        QTRY_VERIFY_WITH_TIMEOUT(m_library->title(idOf("A"))[u"picture"_s].toString() != before, 20000);
        QCOMPARE(colourOf("A"), QColor(Qt::blue));
        // Kept, so that it is there without opening the film again. JPEG changes a colour a little.
        QCOMPARE(QDir(at("cache/covers")).entryList(QDir::Files).size(), 3);
        begin();
        QVERIFY(ready());
        const QString id = m_library->title(idOf("B"))[u"picture"_s].toString();
        QVERIFY(QFile::rename(at("Videos/B.mkv"), at("elsewhere.mkv")));
        QVERIFY(!m_covers->open(id, {200, 300}, false).isNull());
    }
};
QTEST_GUILESS_MAIN(LibraryTest)
#include "library.moc"
