// The queue: what is said, what can be taken back, and what is left on another computer. That last
// needs one: FILES_SHARE is a shared folder without a password, FILES_SHARE_DISK where it is here.
#include "../src/names.h"
#include "../src/network.h"
#include "../src/work.h"
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <sys/stat.h>
#include <unistd.h>

class WorkTest : public QObject
{
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_home;
    std::unique_ptr<Network> m_network;
    std::unique_ptr<Work> m_work;
    QString m_said;
    const QString share = qEnvironmentVariable("FILES_SHARE"), onDisk = qEnvironmentVariable("FILES_SHARE_DISK");

    QString at(const QString &path) const { return m_home->filePath(path); }
    static QString make(const QString &path, const QByteArray &text)
    {
        QDir().mkpath(QFileInfo(path).path());
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(text) == text.size() ? path : QString();
    }
    static QByteArray read(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : "(not there)";
    }
    static QStringList names(const QString &folder) { return QDir(folder).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDir::Name); }
    /// What was said at the end of it.
    QString ended()
    {
        return QTest::qWaitFor([this] { return !m_work->busy(); }, 60000) ? m_said : "It never ended";
    }
    void start()
    {
        m_work.reset();
        m_network = std::make_unique<Network>();
        m_work = std::make_unique<Work>(m_network.get());
        connect(m_work.get(), &Work::told, this, [this](const QString &text) { m_said = text; });
    }
private Q_SLOTS:
    void init()
    {
        m_home = std::make_unique<QTemporaryDir>();
        qputenv("HOME", QFile::encodeName(m_home->path()));
        for (const char *name : {"XDG_DATA_HOME", "XDG_STATE_HOME", "XDG_CONFIG_HOME"})
            qunsetenv(name);
        QVERIFY(QDir().mkpath(at("a")) && QDir().mkpath(at("b")));
        start();
    }
    void cleanup() { m_work.reset(); }

    void eachThingCanBeTakenBack()
    {
        const QString one = make(at("a/one"), "1"), two = make(at("a/two"), "2");
        m_work->move({one, two}, at("b"));
        QCOMPARE(ended(), "Moved to b");
        QCOMPARE(names(at("b")), QStringList({"one", "two"}));
        QCOMPARE(m_work->undo(), "Undo moving");
        m_work->takeBack();
        QCOMPARE(ended(), "Undone");
        QCOMPARE(names(at("a")), QStringList({"one", "two"}));
        QCOMPARE(m_work->undo(), "");
        m_work->copy({one}, at("b"));
        QCOMPARE(ended(), "Copied to b");
        m_work->takeBack();
        QCOMPARE(ended(), "Undone");
        QVERIFY(names(at("b")).isEmpty());
        QCOMPARE(read(one), "1");
        m_work->rename(make(at("a/.settings"), "x"), "settings");
        ended();
        QVERIFY(QFile::exists(at("a/settings")));
        m_work->takeBack();
        QCOMPARE(ended(), "Undone");
        QVERIFY(QFile::exists(at("a/.settings")));
    }
    void oneThatIsGoneDoesNotKeepTheOthers()
    {
        QStringList all;
        for (const char *name : {"1", "2", "3"})
            all << make(at("a/") + name, name);
        m_work->remove(all);
        ended();
        QVERIFY(names(at("a")).isEmpty());
        QVERIFY(QFile::remove(at(".local/share/Trash/files/2")));
        m_work->takeBack();
        ended();
        QCOMPARE(names(at("a")), QStringList{"3"});
        QCOMPARE(m_work->undo(), "Undo deleting");
        m_work->takeBack();
        QCOMPARE(ended(), "Undone");
        QCOMPARE(names(at("a")), QStringList({"1", "3"}));
    }
    void whatWaitsIsStoppedToo()
    {
        m_work->remove({make(at("a/one"), "1")});
        m_work->remove({make(at("a/two"), "2")});
        m_work->stop();
        ended();
        QVERIFY(QFile::exists(at("a/two")));
        QCOMPARE(names(at("a")).size() + disk::bin().size(), 2);
    }

    void onlyWhatWasAskedForIsKept()
    {
        // A stand-in for systemd's, which needs a system that runs. It only turns the text round.
        const QByteArray path = qgetenv("PATH");
        const QString creds = make(at("bin/systemd-creds"), "#!/bin/sh\n[ ! -e \"$HOME/broken\" ] || exit 1\ncase $3 in encrypt) base64 -w0 | rev;; decrypt) rev | base64 -d;; esac\n");
        QVERIFY(QFile::setPermissions(creds, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        qputenv("PATH", QFile::encodeName(at("bin")) + ':' + path);
        const auto kept = [this] { start(); return QStringList{m_network->userFor("smb://nas/x"), m_network->userFor("smb://pc/x")}; };
        // Not before it opened something.
        m_network->signIn("smb://nas/films", "anna", "wrong", true);
        QCOMPARE(kept(), QStringList({"", ""}));
        m_network->signIn("smb://nas/films", "anna", "right", true);
        m_network->remember("smb://nas/films");
        QCOMPARE(kept(), QStringList({"anna", ""}));
        // One for now does not get into the file beside one that is kept.
        m_network->signIn("smb://nas/films", "guest", "for now", false);
        m_network->remember("smb://nas/films");
        m_network->signIn("smb://pc/music", "bob", "b", true);
        m_network->remember("smb://pc/music");
        QCOMPARE(kept(), QStringList({"anna", "bob"}));
        QCOMPARE(m_network->full("smb://nas/films").password(), "right");
        QVERIFY(!read(at(".config/crumpet-files.conf")).contains("right"));
        // When it could not be opened once, it is not lost by the next one that is kept.
        make(at("broken"), "x");
        QCOMPARE(kept(), QStringList({"", ""}));
        QVERIFY(QFile::remove(at("broken")));
        m_network->signIn("smb://pc/music", "carl", "c", true);
        m_network->remember("smb://pc/music");
        QCOMPARE(kept(), QStringList({"anna", "carl"}));
        m_network->forget("smb://nas/films");
        QCOMPARE(kept(), QStringList({"", "carl"}));
        // Nor does forgetting bring it back, when it could not be opened at the start,
        m_network->signIn("smb://nas/films", "anna", "right", true);
        m_network->remember("smb://nas/films");
        make(at("broken"), "x");
        QCOMPARE(kept(), QStringList({"", ""}));
        QVERIFY(QFile::remove(at("broken")));
        m_network->forget("smb://nas/films");
        QCOMPARE(kept(), QStringList({"", "carl"}));
        // or when the others cannot be sealed again.
        m_network->signIn("smb://nas/films", "anna", "right", true);
        m_network->remember("smb://nas/films");
        QCOMPARE(kept(), QStringList({"anna", "carl"}));
        make(at("broken"), "x");
        m_network->forget("smb://nas/films");
        QVERIFY(QFile::remove(at("broken")));
        QCOMPARE(kept(), QStringList({"", ""}));
        qputenv("PATH", path);
    }
    void anotherComputerGetsItWholeOrNotAtAll()
    {
        if (share.isEmpty())
            QSKIP("Needs FILES_SHARE and FILES_SHARE_DISK, a shared folder");
        for (const QString &old : names(onDisk))
            QVERIFY2(false, qPrintable("There is something in " + onDisk + ": " + old));
        // Half of another film, from a copy that was cut off.
        make(onDisk + "/film.mkv.part", QByteArray(20 << 20, 'o'));
        const QByteArray film(30 << 20, 'n');
        m_work->copy({make(at("a/film.mkv"), film)}, share);
        ended();
        QVERIFY(read(onDisk + "/film.mkv") == film);
        QTRY_COMPARE(names(onDisk), QStringList({"film.mkv", "film.mkv.part"}));
        QVERIFY(QFile::remove(onDisk + "/film.mkv.part"));
        // A second one takes nobody's place, and moving puts the original into the bin.
        m_work->move({make(at("a/film.mkv"), "short")}, share);
        ended();
        QVERIFY(read(onDisk + "/film.mkv") == film);
        QCOMPARE(read(onDisk + "/film (2).mkv"), "short");
        QCOMPARE(disk::bin().size(), 1);
        // A folder, also one whose name is taken.
        make(at("a/Trip/deep/x"), "x");
        for (int i = 0; i < 2; ++i) {
            m_work->copy({at("a/Trip")}, share);
            ended();
        }
        QTRY_COMPARE(names(onDisk), QStringList({"Trip", "Trip (2)", "film (2).mkv", "film.mkv"}));
        // A name that it does not take.
        m_work->copy({make(at("a/Why?"), "x")}, share);
        QCOMPARE(ended(), "“Why?” cannot be a name here.");
        // A download that was cut off, beside the whole file: KIO would go on from it.
        QStringList whole;
        for (int i = 0; i < 8; ++i) {
            const QString name = "a/Pairs/" + QString::number(i);
            whole << make(at(name), QByteArray(3 << 20, 'n'));
            make(at(name + ".part"), QByteArray(1 << 20, 'o'));
        }
        m_work->copy({at("a/Pairs")}, share);
        QCOMPARE(ended(), "Copied to " + names::of(share));
        m_work->copy({share + "/Pairs"}, at("b"));
        QCOMPARE(ended(), "Copied to b");
        for (const QString &folder : {onDisk + "/Pairs/", at("b/Pairs/")}) {
            QCOMPARE(names(folder).size(), 16);
            for (const QString &one : std::as_const(whole))
                QVERIFY(read(folder + QFileInfo(one).fileName()) == read(one));
        }
        QVERIFY(QDir(onDisk + "/Pairs").removeRecursively());
        // A folder in it that cannot be read is not left out in silence.
        make(at("a/Part/closed/x"), "x");
        for (const auto rights : {QFile::Permissions(), QFile::Permissions(QFile::ReadOwner)}) { // The second can be listed, but not entered.
            QVERIFY(QFile::setPermissions(at("a/Part/closed"), rights));
            m_work->move({at("a/Part")}, share);
            QCOMPARE(ended(), "“closed” cannot be changed. It is not allowed there.");
            QVERIFY(QFile::exists(at("a/Part")));
        }
        QFile::setPermissions(at("a/Part/closed"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QVERIFY(!names(onDisk).contains("Part"));
        make(at("a/Part/What?"), "x");
        m_work->copy({at("a/Part")}, share);
        QCOMPARE(ended(), "“What?” cannot be a name here.");
        QVERIFY(QFile::remove(at("a/Part/What?")));
        const QByteArray odd = QFile::encodeName(at("a/Part")) + "/caf\xe9";
        QVERIFY(::mkdir(odd.constData(), 0700) == 0);
        m_work->copy({at("a/Part")}, share);
        QVERIFY(ended().endsWith("cannot be a name here."));
        QVERIFY(::rmdir(odd.constData()) == 0 && ::mkfifo(QFile::encodeName(at("a/Part/pipe")).constData(), 0600) == 0);
        m_work->copy({at("a/Part")}, share);
        QCOMPARE(ended(), "“pipe” cannot be changed. It is not allowed there.");
        // The same from there.
        make(onDisk + "/Theirs/closed/x", "x");
        QVERIFY(QFile::setPermissions(onDisk + "/Theirs/closed", QFile::Permissions()));
        m_work->copy({share + "/Theirs"}, at("b"));
        QVERIFY(!ended().startsWith("Copied"));
        QTRY_VERIFY(!names(at("b")).contains("Theirs"));
        QFile::setPermissions(onDisk + "/Theirs/closed", QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QVERIFY(QDir(onDisk + "/Theirs").removeRecursively());
        // Two names that are one over there.
        make(at("a/Two/Readme"), "1");
        make(at("a/Two/readme"), "2");
        m_work->copy({at("a/Two")}, share);
        QCOMPARE(ended(), "Copied to " + names::of(share));
        QCOMPARE(names(onDisk + "/Two").size(), 2);
        QVERIFY(QDir(onDisk + "/Two").removeRecursively());
        QCOMPARE(read(onDisk + "/Trip (2)/deep/x"), "x");
        QTRY_VERIFY(disk::remembered().isEmpty());
        for (const char *name : {"film.mkv", "film (2).mkv"})
            QVERIFY(QFile::remove(onDisk + '/' + name));
        for (const char *name : {"Trip", "Trip (2)"})
            QVERIFY(QDir(onDisk + '/' + name).removeRecursively());
    }
    void whatWasCutOffThereIsClearedAwayLater()
    {
        if (share.isEmpty())
            QSKIP("Needs FILES_SHARE and FILES_SHARE_DISK, a shared folder");
        const QString left = disk::newWorkshopName();
        make(onDisk + '/' + left + "/film.mkv", "half");
        QFile::setPermissions(onDisk + '/' + left, QFile::Permissions(0x7777));
        make(onDisk + "/mine", "mine");
        disk::remember(share + '/' + left);
        start();
        // Once that folder is opened, as then the computer is there.
        m_network->remember(share);
        QTRY_VERIFY(disk::remembered().isEmpty());
        QCOMPARE(names(onDisk), QStringList{"mine"});
        QVERIFY(QFile::remove(onDisk + "/mine"));
    }
    void fromThereNothingIsLedAstray()
    {
        if (share.isEmpty())
            QSKIP("Needs FILES_SHARE and FILES_SHARE_DISK, a shared folder");
        QFile large(onDisk + "/large");
        QVERIFY(large.open(QIODevice::WriteOnly) && large.resize(qint64(1) << 30));
        // Another app puts a link in place of the folder it is made in.
        QVERIFY(QDir().mkpath(at("elsewhere")));
        m_work->copy({share + "/large"}, at("b"));
        QTRY_VERIFY_WITH_TIMEOUT(!names(at("b")).isEmpty() && !names(at("b/") + names(at("b")).first()).isEmpty(), 20000);
        const QString shop = at("b/") + names(at("b")).first();
        QVERIFY(QFile::rename(shop, at("moved")) && QFile::link(at("elsewhere"), shop));
        ended();
        QCOMPARE(names(at("elsewhere")), QStringList());
        QCOMPARE(QFileInfo(at("b/large")).size(), qint64(1) << 30);
        QVERIFY(large.remove());
    }
    void movingThereMakesRoom()
    {
        const QString small = qEnvironmentVariable("FILES_SMALL_DISK");
        if (share.isEmpty() || small.isEmpty())
            QSKIP("Needs FILES_SHARE and FILES_SHARE_DISK, a shared folder, and FILES_SMALL_DISK, 15 MB");
        qputenv("HOME", QFile::encodeName(small));
        const QString last = make(small + "/last", "last");
        QFile full(small + "/full");
        QVERIFY(full.open(QIODevice::WriteOnly | QIODevice::Unbuffered));
        while (full.write(QByteArray(4096, 'x')) == 4096) { }
        const QSignalSpy asked(m_work.get(), &Work::binFull);
        m_work->move({last}, share);
        const QString said = ended();
        QVERIFY(full.remove());
        QCOMPARE(said, "Copied to " + names::of(share));
        // It is asked first, and only then gone.
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked.first().first().toStringList(), QStringList{last});
        QVERIFY(asked.first().last().toBool());
        QVERIFY(QFile::remove(last));
        QCOMPARE(m_work->undo(), "");
        QCOMPARE(read(onDisk + "/last"), "last");
        QVERIFY(QFile::remove(onDisk + "/last"));
    }
    void stoppingAtAnyMomentLeavesNothingThere()
    {
        if (share.isEmpty())
            QSKIP("Needs FILES_SHARE and FILES_SHARE_DISK, a shared folder");
        make(at("a/f"), QByteArray(1 << 20, 'f'));
        for (int i = 0; i < 40; ++i) {
            m_work->copy({at("a/f")}, share);
            QTest::qWait(i); // Not for something to happen, but to come at another moment each time.
            m_work->stop();
            ended();
        }
        QTRY_VERIFY_WITH_TIMEOUT(disk::remembered().isEmpty(), 30000);
        for (const QString &name : names(onDisk)) {
            QVERIFY2(!name.startsWith('.'), qPrintable(name));
            QVERIFY(QFile::remove(onDisk + '/' + name)); // One that was done before the stop.
        }
    }
    void stoppingLeavesNothingThere()
    {
        if (share.isEmpty())
            QSKIP("Needs FILES_SHARE and FILES_SHARE_DISK, a shared folder");
        QFile large(at("a/large"));
        QVERIFY(large.open(QIODevice::WriteOnly) && large.resize(qint64(2) << 30));
        m_work->copy({large.fileName()}, share);
        QTRY_VERIFY_WITH_TIMEOUT(!names(onDisk).isEmpty() && !names(onDisk + '/' + names(onDisk).first()).isEmpty(), 20000);
        m_work->stop();
        QCOMPARE(ended(), "Stopped");
        QTRY_VERIFY_WITH_TIMEOUT(names(onDisk).isEmpty() && disk::remembered().isEmpty(), 20000);
        // The app is closed in the middle of it.
        m_work->copy({large.fileName()}, share);
        QTRY_VERIFY_WITH_TIMEOUT(!names(onDisk).isEmpty() && !names(onDisk + '/' + names(onDisk).first()).isEmpty(), 20000);
        m_work.reset();
        QVERIFY(names(onDisk).isEmpty());
        QVERIFY(disk::remembered().isEmpty());
    }
};
QTEST_GUILESS_MAIN(WorkTest)
#include "work.moc"
