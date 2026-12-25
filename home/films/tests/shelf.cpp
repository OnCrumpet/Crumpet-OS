// What films and series are made of names, and that no text is missing. The names are of films
// that belong to everybody by now, or made up.
#include "../src/scan.h"
#include "../src/seen.h"
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>

using namespace shelf;
using namespace Qt::StringLiterals;

class ShelfTest : public QObject
{
    Q_OBJECT
    /// Paths as they are on a drive. Those with "=" have notes behind it.
    static QList<File> files(const QStringList &paths)
    {
        QList<File> all;
        for (const QString &one : paths) {
            const QString path = u'/' + one.section(u'=', 0, 0);
            File file{path, path.section(u'/', 1, -2), 1000 + all.size(), 5000 + all.size()};
            if (one.contains(u'='))
                file.notes = notesIn(one.section(u'=', 1).toUtf8());
            all << file;
        }
        return all;
    }
    /// "Name (year) cover [pieces]" for each, in the order of their names.
    static QStringList told(const QStringList &paths)
    {
        QStringList all;
        for (const Title &title : titlesOf(files(paths))) {
            QStringList pieces;
            for (const Piece &piece : title.pieces)
                pieces << (piece.episode >= 0 ? u"%1x%2"_s.arg(piece.season).arg(piece.episode) : QString()) + (piece.name.isEmpty() ? QString() : u" "_s + piece.name) + (piece.files.size() > 1 ? u"+%1"_s.arg(piece.files.size()) : QString());
            all << u"%1 (%2) %3 [%4]"_s.arg(title.name).arg(title.year).arg(title.picture.isEmpty() ? u"-"_s : title.picture, pieces.join(u',').trimmed());
        }
        all.sort();
        return all;
    }
private Q_SLOTS:
    void aNameSaysWhatAFilmIsCalled_data()
    {
        QTest::addColumn<QString>("stem");
        QTest::addColumn<QString>("name");
        QTest::addColumn<int>("year");
        const auto row = [](const char *stem, const char *name, int year) { QTest::newRow(stem) << QString::fromUtf8(stem) << QString::fromUtf8(name) << year; };
        row("The General (1926)", "The General", 1926);
        row("The.General.1926.1080p.BluRay.x264", "The General", 1926);
        row("The_General_[1926]", "The General", 1926);
        row("The General (1926) [tmdbid-961] - 1080p", "The General", 1926);
        row("Station 2049 (2017)", "Station 2049", 2017);
        row("Station 2049", "Station 2049", 0); // Not from the future
        row("Sherlock Jr. (1924)", "Sherlock Jr.", 1924);
        row("Sherlock.Jr.1924", "Sherlock Jr", 1924);
        row("1917 (2019)", "1917", 2019);
        row("1994 Christmas", "1994 Christmas", 0);
        row("1994", "1994", 0);
        row("Summer 1987 at the lake", "Summer 1987 at the lake", 0);
        row("Summer 1987", "Summer", 1987);
        row("Wedding 2019-07-14", "Wedding 2019-07-14", 0);
        row("Nosferatu 4K HDR", "Nosferatu", 0);
        row("Der Müller & seine Söhne", "Der Müller & seine Söhne", 0);
        row("月世界旅行 (1902)", "月世界旅行", 1902);
        row("1080p", "1080p", 0);
        row("Dr. Jekyll and Mr. Hyde (1920)", "Dr. Jekyll and Mr. Hyde", 1920);
    }
    void aNameSaysWhatAFilmIsCalled()
    {
        QFETCH(QString, stem);
        QFETCH(QString, name);
        QFETCH(int, year);
        QCOMPARE(named(stem).name, name);
        QCOMPARE(named(stem).year, year);
        QCOMPARE(named(stem).episode, -1);
    }
    void aNameSaysWhichEpisodeItIs()
    {
        const auto is = [](const char *stem, bool inSeason, const QString &expected) {
            const Named one = named(QString::fromUtf8(stem), inSeason);
            const QString said = u"%1|%2|%3|%4"_s.arg(one.name).arg(one.season).arg(one.episode).arg(one.rest);
            if (said != expected)
                qWarning().noquote() << stem << "gave" << said;
            return said == expected;
        };
        QVERIFY(is("Harbour Street S02E05 The Storm", false, u"Harbour Street|2|5|The Storm"_s));
        QVERIFY(is("Harbour.Street.s02e05.The.Storm.720p.x264", false, u"Harbour Street|2|5|The Storm"_s));
        QVERIFY(is("Harbour Street (1999) - 2x05 - The Storm", false, u"Harbour Street|2|5|The Storm"_s));
        QVERIFY(is("S01E01-E02", false, u"|1|1|"_s));
        QVERIFY(is("05 - The Storm", true, u"|-1|5|The Storm"_s));
        QVERIFY(is("Folge 5", true, u"|-1|5|"_s));
        QVERIFY(is("第5話", true, u"|-1|5|"_s));
        QVERIFY(is("05 - The Storm", false, u"05 - The Storm|-1|-1|"_s));
        QVERIFY(is("Clip 1920x1080", false, u"Clip 1920x1080|-1|-1|"_s));
    }
    void aFolderSaysWhichSeasonItIs()
    {
        QCOMPARE(seasonOf(u"Season 01"_s), 1);
        QCOMPARE(seasonOf(u"Staffel 12"_s), 12);
        QCOMPARE(seasonOf(u"2. Staffel"_s), 2);
        QCOMPARE(seasonOf(u"Сезон 3"_s), 3);
        QCOMPARE(seasonOf(u"第2季"_s), 2);
        QCOMPARE(seasonOf(u"Specials"_s), 0);
        QCOMPARE(seasonOf(u"Season of rain"_s), -1);
        QCOMPARE(seasonOf(u"Films"_s), -1);
        QCOMPARE(seasonOf({}), -1);
    }
    void aCoverIsTheOneBesideTheFilm()
    {
        // In a folder of its own
        QCOMPARE(told({"The General (1926)/The General (1926).mkv", "The General (1926)/poster.jpg", "The General (1926)/fanart.jpg"}),
            QStringList{"The General (1926) /The General (1926)/poster.jpg []"});
        QCOMPARE(told({"The General (1926)/video.mkv", "The General (1926)/Folder.JPG"}), QStringList{"The General (1926) /The General (1926)/Folder.JPG []"});
        // Together with others, where the picture of the folder belongs to none of them
        QCOMPARE(told({"Old/Nosferatu (1922).mkv", "Old/Nosferatu (1922)-poster.png", "Old/The General (1926).mkv", "Old/The General (1926).jpg", "Old/Metropolis (1927).mkv", "Old/folder.jpg"}),
            (QStringList{"Metropolis (1927) - []", "Nosferatu (1922) /Old/Nosferatu (1922)-poster.png []", "The General (1926) /Old/The General (1926).jpg []"}));
        // Its own goes before the one of the folder. At the top of a stick there is no folder of one film.
        QCOMPARE(told({"A/B.mkv", "A/poster.jpg", "A/B-poster.jpg"}), QStringList{"B (0) /A/B-poster.jpg []"});
        QCOMPARE(told({"Metropolis (1927).mkv", "folder.jpg"}), QStringList{"Metropolis (1927) - []"});
    }
    void notesGoBeforeNames()
    {
        QCOMPARE(told({"a/x1.mkv", "a/x1.nfo=<movie><title>Le Voyage dans la Lune</title><year>1902</year><actor><title>No</title><name>No</name></actor></movie>\nhttps://example.org"}),
            QStringList{"Le Voyage dans la Lune (1902) - []"});
        QCOMPARE(told({"a/x1.mkv", "a/movie.nfo=<movie><title>Metropolis</title><premiered>1927-01-10</premiered></movie>"}), QStringList{"Metropolis (1927) - []"});
        QCOMPARE(told({"a/Metropolis.mkv", "a/movie.nfo=https://example.org/films/19"}), QStringList{"Metropolis (0) - []"});
        QCOMPARE(told({"a/Metropolis.mkv", "a/movie.nfo=<movie><title>Metro"}), QStringList{"Metropolis (0) - []"});
        QCOMPARE(told({"a/x1.mkv", "a/movie.nfo=<movie><title>Metropolis</title><plot>A ci"}), QStringList{"Metropolis (0) - []"});
        // Small, and gigabytes when each of these words is put in.
        QCOMPARE(notesIn("<?xml version=\"1.0\"?><!DOCTYPE movie [<!ENTITY a \"aaaaaaaaaa\">]><movie><title>&a;&a;&a;</title></movie>"), Notes());
        QCOMPARE(notesIn("<?xml version=\"1.0\"?><!-- of a program --><movie><title>A &amp; B</title></movie>").title, "A & B");
    }
    void episodesMakeASeries()
    {
        QCOMPARE(told({"Series/Harbour Street (1999)/poster.jpg", "Series/Harbour Street (1999)/Season 02/01.mkv", "Series/Harbour Street (1999)/Season 01/Harbour Street S01E02 Fog.mkv",
                     "Series/Harbour Street (1999)/Season 01/Harbour Street S01E01.mkv", "Series/Harbour Street (1999)/Specials/03 - Making of.mkv"}),
            QStringList{"Harbour Street (1999) /Series/Harbour Street (1999)/poster.jpg [1x1,1x2 Fog,2x1,0x3 Making of]"});
        // All in one folder with others
        QCOMPARE(told({"New/Harbour.Street.S01E01.mkv", "New/harbour street s01e02.mkv", "New/The Lighthouse Family 1x01.mkv"}),
            (QStringList{"Harbour Street (0) - [1x1,1x2]", "The Lighthouse Family (0) - [1x1]"}));
        // Notes and a season's picture, without one of the series
        QCOMPARE(told({"H/tvshow.nfo=<tvshow><title>Harbour Street</title><year>1999</year></tvshow>", "H/Season 1/a.mkv", "H/Season 1/folder.jpg",
                     "H/Season 1/a.nfo=<episodedetails><title>Fog</title><season>1</season><episode>4</episode></episodedetails>"}),
            QStringList{"Harbour Street (1999) /H/Season 1/folder.jpg [1x4 Fog]"});
        const auto titles = titlesOf(files({"H/S01E01.mkv", "H/S01E01-thumb.jpg"}));
        QCOMPARE(titles.first().pieces.first().picture, "/H/S01E01-thumb.jpg");
        QCOMPARE(titles.first().name, "H");
    }
    void whatBelongsTogetherIsOneFilm()
    {
        // Cut into two, in a folder of its own
        QCOMPARE(told({"Metropolis (1927)/Metropolis (1927) cd2.avi", "Metropolis (1927)/Metropolis (1927) cd1.avi"}), QStringList{"Metropolis (1927) - [+2]"});
        QCOMPARE(titlesOf(files({"M/M cd2.avi", "M/M cd1.avi"})).first().pieces.first().files, (QStringList{"/M/M cd1.avi", "/M/M cd2.avi"}));
        // One is missing, or they lie among others: then they may be films of their own
        QCOMPARE(told({"M/The Voyage part 1.mkv", "M/The Voyage part 3.mkv"}), (QStringList{"The Voyage part 1 (0) - []", "The Voyage part 3 (0) - []"}));
        QCOMPARE(told({"M/The Voyage part 1.mkv", "M/The Voyage part 2.mkv", "M/Metropolis.mkv"}), (QStringList{"Metropolis (0) - []", "The Voyage part 1 (0) - []", "The Voyage part 2 (0) - []"}));
        QCOMPARE(told({"The Voyage part 2.mkv"}), QStringList{"The Voyage part 2 (0) - []"});
        QCOMPARE(told({"The Voyage (1931) part 2.mkv"}), QStringList{"The Voyage part 2 (1931) - []"});
        // Two versions
        QCOMPARE(told({"Metropolis (1927)/Metropolis (1927) - 1080p.mkv", "Metropolis (1927)/Metropolis (1927) - Restored.mkv"}), QStringList{"Metropolis (1927) - [1080p, Restored]"});
        QCOMPARE(told({"a/Metropolis (1927).mkv", "b/Metropolis (1927).mkv"}).size(), 2);
    }
    void whatIsNoFilmStaysOut()
    {
        QCOMPARE(told({"Metropolis (1927)/Metropolis (1927).mkv", "Metropolis (1927)/Metropolis (1927)-trailer.mkv", "Metropolis (1927)/Extras/How it was made.mkv", "Metropolis (1927)/sample.mkv"}), QStringList{"Metropolis (1927) - []"});
        QCOMPARE(told({"H/Season 1/01.mkv", "H/Extras/Tour.mkv"}).size(), 1);
        // Somebody's own folder of that name, with nothing beside it
        QCOMPARE(told({"Clips/The dog.mkv", "The Trailer.mkv", "Shorts/Fog.mkv"}).size(), 3);
        // A phone's videos are in Photos, except for one with a cover
        QCOMPARE(told({"IMG_1234.MOV", "VID_20240101_120000.mp4", "PXL_20240101_120000000.mp4"}), QStringList());
        QCOMPARE(told({"IMG_1234.MOV", "IMG_1234.jpg"}).size(), 1);
        QCOMPARE(kindOf(u"._Metropolis.mkv"_s), Kind::Nothing);
        QCOMPARE(kindOf(u"mkv"_s), Kind::Nothing);
        for (const char *folder : {"#recycle", "@eaDir", "$RECYCLE.BIN", "VIDEO_TS", "BDMV", ".Trash-1000"})
            QVERIFY2(skipFolder(QString::fromLatin1(folder)), folder);
        QVERIFY(!skipFolder(u"Films"_s));
    }
    void searchingForgivesAccentsAndSigns()
    {
        QVERIFY(finds(u"muller sohne"_s, u"Der Müller & seine Söhne"_s));
        QVERIFY(finds(u"JEKYLL"_s, u"Dr. Jekyll and Mr. Hyde"_s));
        QVERIFY(finds({}, u"Anything"_s));
        QVERIFY(finds(u"月"_s, u"月世界旅行"_s));
        QVERIFY(!finds(u"muller x"_s, u"Der Müller"_s));
    }
    void aFilmIsSeenBeforeItsLastNames()
    {
        const qint64 hour = 3'600'000;
        QCOMPARE(seen(0, hour), Seen::No);
        QCOMPARE(seen(30'000, hour), Seen::No);
        QCOMPARE(seen(hour / 2, hour), Seen::Partly);
        QCOMPARE(seen(hour * 95 / 100, hour), Seen::Whole);
        QCOMPARE(seen(40'000, 120'000), Seen::Partly); // A short one
        QCOMPARE(seen(1000, 0), Seen::No);
    }
    void whereOneStoppedIsKept()
    {
        QTemporaryDir folder;
        const QString file = folder.filePath("seen.conf");
        {
            SeenFilms seen(file);
            seen.reached("a", 0, 1, 1'000'000, 3'000'000);
            seen.reached("b", 0, 2, 2'990'000, 3'000'000); // The end of the first of two parts is not the end
            seen.reached("c", 0, 1, 2'990'000, 3'000'000);
            seen.reached("d", 0, 1, 1'000'000, 3'000'000);
            seen.reached("d", 0, 1, 2'000, 3'000'000); // Only looked at again
            seen.setWhole("e", true);
            seen.setWhole("e", false);
        }
        const SeenFilms seen(file);
        QCOMPARE(seen.of("a").place, 1'000'000);
        QVERIFY(!seen.of("a").whole && !seen.of("b").whole && seen.of("c").whole);
        QCOMPARE(seen.of("d").place, 1'000'000);
        QCOMPARE(seen.of("e").when, 0);
        QCOMPARE(seen.of("z").when, 0);
    }
    void foldersAreLookedThrough()
    {
        QTemporaryDir top;
        const auto make = [&](const QString &path, const QByteArray &text) {
            QDir().mkpath(QFileInfo(top.filePath(path)).path());
            QFile file(top.filePath(path));
            return file.open(QIODevice::WriteOnly) && file.write(text) == text.size();
        };
        const QByteArray film(5000, 'x');
        QVERIFY(make("Films/Metropolis (1927)/Metropolis.mkv", film) && make("Films/Metropolis (1927)/movie.nfo", "<movie><title>Metropolis</title><plot>A city.</plot></movie>")
            && make("Films/Metropolis (1927)/poster.jpg", "x") && make("Films/#recycle/Old.mkv", film) && make("Films/code/main.ts", film) && make("Photos/a.jpg", "x") && make("Films/tiny.mkv", "x"));
        QVERIFY(QDir(top.path()).mkpath("Loop") && QFile::link(top.path(), top.filePath("Loop/again")));
        std::atomic_bool stop = false;
        const auto all = scan::look(top.path(), {QString()}, {}, stop);
        QVERIFY(all.whole);
        QCOMPARE(all.files.size(), 3);
        const auto titles = titlesOf(all.files);
        QCOMPARE(titles.size(), 1);
        QCOMPARE(titles.first().plot, "A city.");
        QCOMPARE(titles.first().year, 1927);
        QCOMPARE(titles.first().pieces.first().files.first(), "/Films/Metropolis (1927)/Metropolis.mkv");

        // The cover of a series lies above the folders with the episodes. That is no folder of films.
        QTemporaryDir other;
        QVERIFY(QDir(other.path()).mkpath("H/Season 1") && QFile::copy(top.filePath("Photos/a.jpg"), other.filePath("H/poster.jpg")) && QFile::copy(top.filePath("Photos/a.jpg"), other.filePath("H/a.jpg"))
            && QFile::copy(top.filePath("Films/Metropolis (1927)/Metropolis.mkv"), other.filePath("H/Season 1/01.mkv")));
        const auto series = scan::look(other.path(), {QString()}, {}, stop);
        QCOMPARE(series.files.size(), 2);
        QCOMPARE(titlesOf(series.files).first().picture, "/H/poster.jpg");

        // Kept and read back, but only for the same place
        const QByteArray kept = scan::pack("smb://nas/films", all.files);
        const auto again = scan::unpack("smb://nas/films", kept);
        QCOMPARE(again.size(), 3);
        QCOMPARE(titlesOf(again).first().plot, "A city.");
        QVERIFY(scan::unpack("smb://nas/other", kept).isEmpty());
        for (const QByteArray &broken : {QByteArray(), QByteArray("x"), kept.first(kept.size() / 2), QByteArray("\xff\xff\xff\xffxxxx")})
            QVERIFY(scan::unpack("smb://nas/films", broken).isEmpty());

        // Gone, or told to stop, is not the same as empty: what was known then stays
        QVERIFY(!scan::look(top.filePath("away"), {QString()}, {}, stop).whole);
        stop = true;
        QVERIFY(!scan::look(top.path(), {QString()}, {}, stop).whole);
    }
    void everyTextIsInEveryLanguage()
    {
        const QDir here(QStringLiteral(FILMS_DIR));
        const auto textOf = [](const QString &path) { QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
        QSet<QString> texts;
        const auto gather = [&](const QString &path) {
            static const QRegularExpression text("(?:\\btr|qsTr)\\(\"((?:[^\"\\\\]|\\\\.)*)\"\\)");
            for (auto found = text.globalMatch(QString::fromUtf8(textOf(path))); found.hasNext();)
                texts << found.next().captured(1);
        };
        for (const char *folder : {"ui", "src"})
            for (const QString &name : QDir(here.filePath(folder)).entryList({"*.qml", "*.cpp", "*.h"}))
                gather(here.filePath(folder) + '/' + name);
        // What this app takes from its neighbours.
        for (const char *file : {"../photos/src/drives.cpp", "../photos/src/looks.h", "../files/src/network.cpp", "../ui/Keyboard.qml"})
            gather(here.filePath(file));
        QVERIFY(texts.size() > 50);
        const auto files = QDir(here.filePath("words")).entryList({"*.json"});
        QCOMPARE(files.size(), 11); // English needs none.
        const QByteArray tile = textOf(here.filePath("session/io.github.oncrumpet.films.desktop"));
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
QTEST_GUILESS_MAIN(ShelfTest)
#include "shelf.moc"
