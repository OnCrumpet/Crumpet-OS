// Games that come from Flathub and what each child saves in them, with a stand-in for Flatpak.
#include "../src/fetch.h"
#include "../src/saves.h"
#include <QDir>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
using namespace Qt::StringLiterals;

class GamesTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    const QString maze = u"org.gottcode.CuteMaze"_s, rota = u"net.hhoney.rota"_s;

    QString at(const QString &name) const { return m_dir.filePath(name); }
    static void write(const QString &path, const QByteArray &text = {})
    {
        QDir().mkpath(QFileInfo(path).path());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
    }
    /// What Flatpak was asked to add, in this order.
    QStringList asked() const
    {
        QFile file(at(u"asked"_s));
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).split(u'\n', Qt::SkipEmptyParts) : QStringList();
    }
    static QString state(const Fetch &fetch, const QString &id) { return fetch.coming().value(id).toString(); }

private Q_SLOTS:
    void initTestCase()
    {
        // It ends when the file "go" is there: with 1 if "fails" is there too. When it is stopped it says so.
        write(at(u"bin/flatpak"_s), "#!/bin/bash\ncd \"${0%/*}/..\"\ntrap 'touch stopped; exit 143' TERM\necho \"${!#}\" >> asked\n"
                                    "echo \"$LC_ALL\" > language\necho Looking for matches…\n"
                                    "while [ ! -e go ]; do sleep 0.02; if [ -e far ]; then cat far; rm far; fi; done\n[ ! -e fails ]\n");
        QVERIFY(QFile::setPermissions(at(u"bin/flatpak"_s), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        qputenv("PATH", at(u"bin"_s).toUtf8() + ":" + qgetenv("PATH"));
        qputenv("XDG_DATA_HOME", at(u"data"_s).toUtf8());
        qunsetenv("FLATPAK_USER_DIR");
    }
    void init()
    {
        for (const char *name : {"asked", "go", "fails", "stopped", "kept", "far", "language"})
            QFile::remove(at(QLatin1StringView(name)));
        QDir(at(u"data"_s)).removeRecursively();
    }

    void oneYesFetchesOnce()
    {
        QSettings settings(at(u"kept"_s), QSettings::IniFormat);
        Fetch fetch(&settings);
        QSignalSpy came(&fetch, &Fetch::came), couldNot(&fetch, &Fetch::couldNot);
        fetch.add(maze);
        fetch.add(maze);
        fetch.add(rota);
        QTRY_COMPARE(asked(), QStringList{maze}); // The other one waits.
        write(at(u"go"_s));
        QTRY_COMPARE(asked(), QStringList({maze, rota}));
        // Both were added, and nobody saw the entries yet.
        QTest::qWait(300);
        QCOMPARE(asked(), QStringList({maze, rota}));
        QCOMPARE(state(fetch, maze), u"comes"_s);
        fetch.see({maze, rota});
        QCOMPARE(came.count(), 2);
        QCOMPARE(couldNot.count(), 0);
        QVERIFY(fetch.coming().isEmpty());
        fetch.add(maze); // It is here.
        QVERIFY(fetch.coming().isEmpty());
    }
    void itSaysHowFarItIs()
    {
        QSettings settings(at(u"kept"_s), QSettings::IniFormat);
        Fetch fetch(&settings);
        const auto says = [this](const QByteArray &text) { write(at(u"new"_s), text); QVERIFY(QFile::rename(at(u"new"_s), at(u"far"_s))); };
        int last = 0;
        bool back = false;
        connect(&fetch, &Fetch::further, &fetch, [&] { const int far = fetch.far().value(maze, last).toInt(); back = back || far < last; last = far; });
        fetch.add(maze);
        fetch.add(rota);
        QTRY_COMPARE(asked(), QStringList{maze});
        QVERIFY(fetch.far().isEmpty());
        says("Installing 1/2…  40%  1.0 MB/s\n");
        QTRY_COMPARE(fetch.far(), QVariantMap({{maze, 20}}));
        says("Installing 1/2…  30%\nInstalling 2/2…  10%\n");
        QTRY_COMPARE(fetch.far(), QVariantMap({{maze, 55}}));
        QVERIFY(!back);
        QFile language(at(u"language"_s));
        QVERIFY(language.open(QIODevice::ReadOnly));
        QCOMPARE(language.readAll(), "C.UTF-8\n");
        // The next one begins anew.
        write(at(u"go"_s));
        QTRY_COMPARE(asked().size(), 2);
        QTRY_VERIFY(fetch.far().isEmpty());
        fetch.giveUp(maze);
        fetch.giveUp(rota);
        QVERIFY(QFile::remove(at(u"go"_s)));
        fetch.add(maze);
        QTRY_COMPARE(asked().size(), 3);
        says("Installing…  70%\n");
        QTRY_COMPARE(fetch.far(), QVariantMap({{maze, 70}}));
        fetch.giveUp(maze);
        QVERIFY(fetch.far().isEmpty());
    }
    void whatFailsIsToldAndTriedAgainWhenAsked()
    {
        QSettings settings(at(u"kept"_s), QSettings::IniFormat);
        Fetch fetch(&settings);
        QSignalSpy couldNot(&fetch, &Fetch::couldNot);
        write(at(u"fails"_s));
        write(at(u"go"_s));
        fetch.add(maze);
        QTRY_COMPARE(couldNot.count(), 1);
        QCOMPARE(state(fetch, maze), u"failed"_s);
        QTest::qWait(200);
        QCOMPARE(asked().size(), 1);
        fetch.add(maze);
        QCOMPARE(state(fetch, maze), u"comes"_s);
        QTRY_COMPARE(couldNot.count(), 2);
        QCOMPARE(asked().size(), 2);
    }
    void whatNeverShowsUpFailed()
    {
        QSettings settings(at(u"kept"_s), QSettings::IniFormat);
        Fetch fetch(&settings);
        fetch.patience = 50;
        QSignalSpy couldNot(&fetch, &Fetch::couldNot);
        write(at(u"go"_s));
        fetch.add(maze);
        QTRY_COMPARE(couldNot.count(), 1);
        QCOMPARE(asked().size(), 1);
    }
    void givenAgainItHasItsWholeTimeAgain()
    {
        QSettings settings(at(u"kept"_s), QSettings::IniFormat);
        Fetch fetch(&settings);
        fetch.patience = 1000;
        QSignalSpy couldNot(&fetch, &Fetch::couldNot);
        write(at(u"go"_s));
        fetch.add(maze);
        QTRY_COMPARE(asked().size(), 1);
        QTest::qWait(700);
        fetch.giveUp(maze);
        QElapsedTimer since;
        since.start();
        fetch.add(maze);
        QTRY_COMPARE(couldNot.count(), 1);
        QVERIFY2(since.elapsed() >= 900, qPrintable(QString::number(since.elapsed())));
    }
    void aNewStartFetchesNothingByItself()
    {
        QSettings settings(at(u"kept"_s), QSettings::IniFormat);
        {
            Fetch fetch(&settings);
            fetch.add(maze);
            QTRY_COMPARE(asked().size(), 1);
        }
        Fetch fetch(&settings);
        QCOMPARE(state(fetch, maze), u"failed"_s);
        fetch.see({rota});
        QTest::qWait(200);
        QCOMPARE(asked().size(), 1);
        // It came all the same, for example with Crumpet Market.
        QSignalSpy came(&fetch, &Fetch::came);
        fetch.see({maze});
        QCOMPARE(came.count(), 1);
        QVERIFY(Fetch(&settings).coming().isEmpty());
    }
    void whatNobodyWantsIsStopped()
    {
        QSettings settings(at(u"kept"_s), QSettings::IniFormat);
        Fetch fetch(&settings);
        QSignalSpy couldNot(&fetch, &Fetch::couldNot);
        fetch.add(maze);
        fetch.add(rota);
        QTRY_COMPARE(asked(), QStringList{maze});
        fetch.giveUp(maze);
        QTRY_VERIFY(QFile::exists(at(u"stopped"_s)));
        QTRY_COMPARE(asked(), QStringList({maze, rota})); // The next one's turn.
        QCOMPARE(couldNot.count(), 0);
        QVERIFY(!fetch.coming().contains(maze));
        fetch.giveUp(rota);
    }

    void eachChildHasAPlaceThatTheRepairLeavesAlone()
    {
        const QString home = saves::homeOf(u"c1"_s);
        QCOMPARE(home, at(u"data/crumpet-children/c1"_s));
        QVERIFY(home != saves::homeOf(u"c2"_s));
        for (const char *no : {"", "grown", "../x", "c1/..", "c"})
            QCOMPARE(saves::homeOf(QLatin1StringView(no)), QString());
        const auto with = saves::environmentOf(u"c1"_s, maze);
        QCOMPARE(with.value(u"HOME"_s), home);
        // What a grown-up forbade a game is still found.
        QCOMPARE(with.value(u"FLATPAK_USER_DIR"_s), at(u"data/flatpak"_s));
        QCOMPARE(with.value(u"USER"_s), qEnvironmentVariable("USER"));
        QCOMPARE(saves::environmentOf(u"c1"_s, u"net.supertuxkart.SuperTuxKart"_s).value(u"USER"_s), u"Player"_s);
    }
    void whatChildrenLeaveBehindGoes()
    {
        const auto saved = [this] { return QDir(at(u"data/crumpet-children"_s)).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name); };
        for (const char *child : {"c1", "c2", "c3", "c10", "other"})
            write(at(u"data/crumpet-children/"_s + QLatin1StringView(child) + u"/.var/app/x/save"_s));
        write(at(u"data/theirs"_s));
        for (const char *no : {"", "..", "other", "c1/.."})
            saves::forget(QLatin1StringView(no));
        QCOMPARE(saved().size(), 5);
        saves::forget(u"c1"_s);
        QCOMPARE(saved(), QStringList({u"c10"_s, u"c2"_s, u"c3"_s, u"other"_s}));
        saves::tidy({}); // Nobody is there: it can be that the profiles were lost.
        saves::tidy({u"c1"_s});
        QCOMPARE(saved().size(), 4);
        saves::tidy({u"c3"_s});
        QCOMPARE(saved(), QStringList({u"c10"_s, u"c3"_s, u"other"_s}));
        QVERIFY(QFile::exists(at(u"data/theirs"_s)));
    }
};
QTEST_GUILESS_MAIN(GamesTest)
#include "games.moc"
