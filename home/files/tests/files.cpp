// What is done to people's files, on a real disk in a temporary home, and that no text is missing.
#include "../src/disk.h"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

using namespace disk;
using namespace Qt::StringLiterals;

class FilesTest : public QObject
{
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_home;
    QString at(const QString &path) const { return m_home->filePath(path); }
    QString make(const QString &path, const QByteArray &text = "text") const
    {
        QDir().mkpath(QFileInfo(at(path)).path());
        QFile file(at(path));
        return file.open(QIODevice::WriteOnly) && file.write(text) == text.size() ? at(path) : QString();
    }
    static QByteArray read(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : "(not there)"_ba;
    }
    /// Every name under a folder, also hidden ones.
    QStringList names(const QString &folder) const
    {
        QStringList all;
        QDirIterator items(at(folder), QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (items.hasNext())
            all << QDir(at(folder)).relativeFilePath(items.next());
        all.sort();
        return all;
    }
private Q_SLOTS:
    void init()
    {
        m_home = std::make_unique<QTemporaryDir>();
        qputenv("HOME", QFile::encodeName(m_home->path()));
        for (const char *name : {"XDG_DATA_HOME", "XDG_STATE_HOME"})
            qunsetenv(name);
        for (const char *folder : {"a", "b"})
            QVERIFY(QDir().mkpath(at(QString::fromLatin1(folder))));
    }
    void aCopyIsTheSameAndLeavesNothingElse()
    {
        QByteArray large(40 << 20, 'x');
        large[30 << 20] = 'y';
        const QString from = make("a/film.mkv", large);
        const auto old = QDateTime::fromSecsSinceEpoch(1500000000);
        {
            QFile file(from);
            QVERIFY(file.open(QIODevice::ReadWrite) && file.setFileTime(old, QFileDevice::FileModificationTime));
        }
        Meter meter;
        const Result made = copy(from, at("b"), meter);
        QVERIFY(made);
        QCOMPARE(made.path, at("b/film.mkv"));
        QVERIFY(read(made.path) == large);
        QCOMPARE(QFileInfo(made.path).lastModified(), old);
        QCOMPARE(meter.bytes.load(), qint64(large.size()));
        QCOMPARE(names("b"), QStringList{"film.mkv"});
        QVERIFY(QFile::exists(from));
    }
    void nothingIsEverReplaced()
    {
        const QString from = make("a/note.txt", "new");
        make("b/note.txt", "old");
        make("b/note (2).txt", "older");
        Meter meter;
        QCOMPARE(copy(from, at("b"), meter).path, at("b/note (3).txt"));
        QCOMPARE(move(from, at("b"), meter).path, at("b/note (4).txt"));
        QCOMPARE(read(at("b/note.txt")), "old");
        QCOMPARE(read(at("b/note (2).txt")), "older");
        QCOMPARE(rename(at("b/note.txt"), "note (2).txt").why, Why::Taken);
        QCOMPARE(read(at("b/note (2).txt")), "older");
        // Also in the same folder.
        QCOMPARE(copy(at("b/note.txt"), at("b"), meter).path, at("b/note (5).txt"));
        // And where the name is a link that leads nowhere.
        QVERIFY(QFile::link("/nowhere", at("a/link")));
        QCOMPARE(freeName(at("a"), "link"), "link (2)");
    }
    void namesGetTheirNumber()
    {
        for (const char *name : {"a.tar.gz", "Mr. Bean", "plain", ".hidden", "x.mp4"})
            make(QString("a/") + name);
        QCOMPARE(freeName(at("a"), "a.tar.gz"), "a (2).tar.gz");
        QCOMPARE(freeName(at("a"), "Mr. Bean"), "Mr. Bean (2)");
        QCOMPARE(freeName(at("a"), "plain"), "plain (2)");
        QCOMPARE(freeName(at("a"), ".hidden"), ".hidden (2)");
        QCOMPARE(freeName(at("a"), "new"), "new");
        const QString longest = QString(83, QChar(0x3042)) + ".mp4"; // 253 bytes
        make("a/" + longest);
        const QString next = freeName(at("a"), longest);
        QVERIFY(next.endsWith(" (2).mp4") && QFile::encodeName(next).size() <= 255);
    }
    void badNamesAreRefused()
    {
        const QString file = make("a/note.txt");
        for (const QString &name : {u""_s, u" "_s, u".."_s, u".x"_s, u"a/b"_s, u"../b/x"_s, QString(300, u'x')})
            QCOMPARE(rename(file, name).why, Why::BadName);
        QCOMPARE(rename(file, "Größe 1.txt").path, at("a/Größe 1.txt"));
        QCOMPARE(makeFolder(at("a"), "New").path, at("a/New"));
        QCOMPARE(makeFolder(at("a"), "New").why, Why::Taken);
    }
    void aFolderIsCopiedWhole()
    {
        make("a/Trip/one.jpg", "1");
        make("a/Trip/deep/.two", "2");
        QVERIFY(QDir().mkpath(at("a/Trip/empty")));
        QVERIFY(QFile::link("one.jpg", at("a/Trip/link")));
        QVERIFY(QFile::link("/", at("a/Trip/all"))); // Not followed, or it would copy the disk.
        Meter meter;
        QVERIFY(copy(at("a/Trip"), at("b"), meter));
        QCOMPARE(names("b/Trip"), names("a/Trip"));
        QCOMPARE(read(at("b/Trip/deep/.two")), "2");
        QCOMPARE(QFile(at("b/Trip/link")).symLinkTarget(), at("b/Trip/one.jpg"));
        QCOMPARE(weigh({at("a/Trip")}, meter.stop), 2);
    }
    void aFolderDoesNotGoIntoItself()
    {
        make("a/Trip/deep/x");
        const QStringList before = names("a");
        Meter meter;
        for (const char *to : {"a/Trip", "a/Trip/deep"}) {
            QCOMPARE(copy(at("a/Trip"), at(to), meter).why, Why::IntoItself);
            QCOMPARE(move(at("a/Trip"), at(to), meter).why, Why::IntoItself);
        }
        QCOMPARE(names("a"), before);
        // But one with a similar name is another one.
        QVERIFY(QDir().mkpath(at("a/Trip 2")));
        QVERIFY(move(at("a/Trip"), at("a/Trip 2"), meter));
        // Moved to where it is, it stays.
        QCOMPARE(move(at("a/Trip 2"), at("a"), meter).path, at("a/Trip 2"));
    }
    void aStoppedOrBrokenCopyLeavesNothing()
    {
        make("a/Trip/one", QByteArray(1000, '1'));
        make("a/Trip/two", QByteArray(1000, '2'));
        Meter stopped;
        stopped.stop = true;
        QCOMPARE(copy(at("a/Trip"), at("b"), stopped).why, Why::Stopped);
        QCOMPARE(stopped.bytes.load(), 0); // At once, and not when all of it was copied.
        QVERIFY(names("b").isEmpty());
        // Something in it that is no file and would be read for ever.
        QCOMPARE(mkfifo(QFile::encodeName(at("a/Trip/pipe")).constData(), 0600), 0);
        Meter meter;
        const Result broken = copy(at("a/Trip"), at("b"), meter);
        QVERIFY(!broken);
        QCOMPARE(broken.path, at("a/Trip/pipe"));
        QVERIFY(names("b").isEmpty());
    }
    void aNameThatIsNoTextIsCopiedToo()
    {
        make("a/old/one");
        const QByteArray name = "/caf\xe9.txt";
        FILE *file = fopen((QFile::encodeName(at("a/old")) + name).constData(), "w");
        QVERIFY(file && fclose(file) == 0);
        Meter meter;
        QVERIFY(copy(at("a/old"), at("b"), meter));
        QCOMPARE(access((QFile::encodeName(at("b/old")) + name).constData(), F_OK), 0);
    }
    void aFullDiskIsSaidAndLeavesNothing()
    {
        // A disk of its own, small: only where the test may make one.
        const QString small = qEnvironmentVariable("FILES_SMALL_DISK");
        if (small.isEmpty())
            QSKIP("Needs FILES_SMALL_DISK, a folder on a disk with less than 20 MB");
        QVERIFY(room(small) < 0);
        const QString large = make("a/large", QByteArray(30 << 20, 'x'));
        const auto before = list(small, true).size();
        Meter meter;
        QCOMPARE(copy(large, small, meter).why, Why::Full);
        QCOMPARE(move(large, small, meter).why, Why::Full);
        QCOMPARE(list(small, true).size(), before);
        QVERIFY(QFile::exists(large));
        // What fits goes to the other disk, and the original to the bin.
        const QString little = make("a/little", "abc");
        const Result moved = move(little, small, meter);
        QVERIFY(moved);
        QCOMPARE(read(moved.path), "abc");
        QVERIFY(!QFile::exists(little));
        QCOMPARE(bin().size(), 1);
        QVERIFY(QFile::remove(moved.path));
        // With no room at all there is none for the bin's note either. What is to go can still go.
        const QByteArray home = qgetenv("HOME");
        qputenv("HOME", QFile::encodeName(small));
        QFile last(small + "/last");
        QVERIFY(last.open(QIODevice::WriteOnly | QIODevice::Unbuffered));
        const QByteArray piece(4096, 'x');
        while (last.write(piece) > 0) { }
        last.close();
        const Why why = toBin(last.fileName()).why;
        // Nor when it is moved away, which is how people make room.
        const Result away = move(last.fileName(), at("b"), meter);
        const bool still = QFile::exists(last.fileName());
        const Result gone = destroy(last.fileName());
        qputenv("HOME", home);
        QCOMPARE(why, Why::Full);
        QVERIFY(gone);
        QVERIFY(away && away.kept && still); // Nothing goes for good without a question.
        QVERIFY(QFileInfo(at("b/last")).size() > 0);
        QVERIFY(!QFile::exists(last.fileName()));
    }
    void whatAPowerCutLeftIsRemoved()
    {
        make("b/mine");
        const auto shop = workshop(at("b"));
        QVERIFY(shop != nullptr);
        make("b/" + QFileInfo(shop->path).fileName() + "/half");
        QCOMPARE(names("b").size(), 3);
        // The next start.
        clean();
        QCOMPARE(names("b"), QStringList{"mine"});
        clean();
        // A list that was changed by someone does not remove anything else.
        QFile list(at(".local/state/crumpet-files/unfinished"));
        QVERIFY(list.open(QIODevice::WriteOnly));
        list.write((at("b") + '\n').toUtf8());
        list.close();
        clean();
        QCOMPARE(names("b"), QStringList{"mine"});
    }
    // An app that may write to one folder only is not to reach others through this one.
    void aLinkInPlaceOfAWorkshopLeadsNowhere()
    {
        make("a/deep/dear");
        const auto shop = workshop(at("b"));
        QVERIFY(shop != nullptr);
        QVERIFY(QFile::rename(shop->path, at("b/elsewhere")));
        QVERIFY(QFile::link(at("a"), shop->path));
        QCOMPARE(list(shop->in(), true).size(), 0);
        leave(shop->path);
        QCOMPARE(names("a"), QStringList({"deep", "deep/dear"}));
        QCOMPARE(names("b"), QStringList{"elsewhere"});
        // The same for one that is found at the next start.
        const auto other = workshop(at("b"));
        QVERIFY(QDir().rmdir(other->path) && QFile::link(at("a"), other->path));
        clean();
        QCOMPARE(names("a"), QStringList({"deep", "deep/dear"}));
    }
    void workshopsElsewhereAreRememberedAndNotTouched()
    {
        const QString there = "smb://nas/films/" + newWorkshopName();
        remember(there);
        remember("smb://nas/films/mine");
        clean();
        QCOMPARE(remembered(), QStringList{there});
        forget(there);
        QVERIFY(remembered().isEmpty());
    }
    void aCopyStopsInTheMiddleOfAFile()
    {
        QFile large(at("a/large"));
        QVERIFY(large.open(QIODevice::WriteOnly) && large.resize(qint64(2) << 30));
        Meter meter;
        std::thread person([&meter] {
            while (meter.bytes == 0 && !meter.stop)
                std::this_thread::yield();
            meter.stop = true;
        });
        const Result result = copy(large.fileName(), at("b"), meter);
        const bool early = meter.stop;
        meter.stop = true;
        person.join();
        QVERIFY(early);
        QCOMPARE(result.why, Why::Stopped);
        QVERIFY(meter.bytes < large.size());
        QVERIFY(names("b").isEmpty());
    }
    void aFileThatWasHiddenMayStayHidden()
    {
        const QString seen = rename(make("a/.settings"), "settings").path;
        QCOMPARE(seen, at("a/settings"));
        QCOMPARE(rename(seen, ".settings").why, Why::BadName);
        QCOMPARE(rename(seen, ".settings", true).path, at("a/.settings"));
        QCOMPARE(rename(at("a/.settings"), ".other").path, at("a/.other"));
        QCOMPARE(rename(at("a/.other"), "..", true).why, Why::BadName);
    }
    void whatHasNoNoteComesBackToo()
    {
        const Result gone = toBin(make("a/film", "mine"));
        QFile info(at(".local/share/Trash/info/film.trashinfo"));
        QVERIFY(info.open(QIODevice::WriteOnly | QIODevice::Truncate));
        info.close();
        QCOMPARE(bin().first().from, at("film"));
        QCOMPARE(fromBin(gone.path).path, at("film"));
        QCOMPARE(read(at("film")), "mine");
    }
    void deletingCanBeTakenBack()
    {
        const QString file = make("a/100% größer\n.txt", "mine");
        const Result gone = toBin(file);
        QVERIFY(gone);
        QVERIFY(!QFile::exists(file));
        QCOMPARE(bin().size(), 1);
        QCOMPARE(bin().first().from, file);
        QCOMPARE(bin().first().path, gone.path);
        QVERIFY(bin().first().when.secsTo(QDateTime::currentDateTime()) < 60);
        QCOMPARE(fromBin(gone.path).path, file);
        QCOMPARE(read(file), "mine");
        QVERIFY(bin().isEmpty());
        QVERIFY(names(".local/share/Trash/info").isEmpty());
        QVERIFY(!fromBin(gone.path)); // A second time there is nothing.
    }
    void takingBackReplacesNothingAndMakesTheFolder()
    {
        const QString file = make("a/deep/note.txt", "first");
        const Result first = toBin(file);
        make("a/deep/note.txt", "second");
        const Result second = toBin(file);
        QVERIFY(first.path != second.path);
        make("a/deep/note.txt", "third");
        QCOMPARE(fromBin(first.path).path, at("a/deep/note (2).txt"));
        QCOMPARE(read(at("a/deep/note.txt")), "third");
        QVERIFY(QDir(at("a/deep")).removeRecursively());
        QCOMPARE(fromBin(second.path).path, file);
        QCOMPARE(read(file), "second");
    }
    void onlyWhatIsInTheBinIsErased()
    {
        const QString kept = make("a/files/kept"), folder = at("a/Trip");
        make("b/outside/x");
        make("a/Trip/one");
        QVERIFY(QFile::link(at("b/outside"), at("a/Trip/link")));
        QVERIFY(!erase({at("a/Trip/one"), {}, {}}));
        QVERIFY(!erase({kept, {}, {}})); // The bin's own folder has that name too.
        QVERIFY(QFile::exists(kept));
        QVERIFY(toBin(folder));
        QVERIFY(toBin(make("a/other")));
        const auto all = bin();
        QCOMPARE(all.size(), 2);
        for (const Binned &one : all)
            if (one.from == folder)
                QVERIFY(erase(one));
        QCOMPARE(bin().size(), 1);
        QVERIFY(QFile::exists(at("b/outside/x"))); // The link is gone, not where it leads.
    }
    void aListSaysWhatIsThere()
    {
        make("a/.hidden");
        make("a/seen", "123");
        QVERIFY(QDir().mkpath(at("a/folder")));
        Result result;
        QCOMPARE(list(at("a"), false, &result).size(), 2);
        QVERIFY(result);
        QCOMPARE(list(at("a"), true).size(), 3);
        QVERIFY(list(at("nothing"), false, &result).isEmpty());
        QCOMPARE(result.why, Why::Gone);
    }
    // A text without a translation shows up in English in the middle of another language.
    void everyLanguageHasEveryText()
    {
        const auto textOf = [](const QString &path) {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        };
        const QDir here(FILES_DIR);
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
        gather(here.filePath("../photos/src/drives.cpp"));
        gather(here.filePath("../ui/Keyboard.qml"));
        QVERIFY(texts.size() > 60);
        const auto files = QDir(here.filePath("words")).entryList({"*.json"});
        QCOMPARE(files.size(), 11); // English needs none.
        const QByteArray tile = textOf(here.filePath("session/io.github.oncrumpet.files.desktop"));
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
QTEST_GUILESS_MAIN(FilesTest)
#include "files.moc"
