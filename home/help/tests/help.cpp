#include "../../src/door.h"
#include "../src/help.h"
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class HelpTest : public QObject
{
    Q_OBJECT
    static QVariantMap answer(const char *id, bool child = false, const char *now = nullptr)
    {
        QVariantMap one{{"id", id}, {"ask", id}};
        if (child)
            one["child"] = true;
        if (now)
            one["now"] = now;
        return one;
    }
    const QVariantList topics{QVariantMap{{"name", "Sound"}, {"answers", QVariantList{answer("silent", true, "silent"), answer("place")}}},
                              QVariantMap{{"name", "Internet"}, {"answers", QVariantList{answer("connect", false, "offline")}}}};
    static QStringList ids(const QVariantList &topics)
    {
        QStringList all;
        for (const QVariant &topic : topics) {
            all << topic.toMap()["name"].toString() + ":";
            const auto answers = topic.toMap()["answers"].toList();
            for (const QVariant &one : answers)
                all.last() += " " + one.toMap()["id"].toString();
        }
        return all;
    }
private Q_SLOTS:
    void aGrownUpSeesAll()
    {
        QCOMPARE(ids(answersFor(topics, true, {}, "Now")), QStringList({"Sound: silent place", "Internet: connect"}));
    }
    void whatIsWrongComesFirst()
    {
        QCOMPARE(ids(answersFor(topics, true, {"offline"}, "Now")), QStringList({"Now: connect", "Sound: silent place", "Internet: connect"}));
    }
    void aChildSeesWhatIsForChildren()
    {
        QCOMPARE(ids(answersFor(topics, false, {"offline", "silent"}, "Now")), QStringList({"Now: silent", "Sound: silent"}));
    }
    void aSilentHomeScreenMayBeAChilds()
    {
        QVERIFY(!isGrown({}, "crumpet-bigscreen"));
        QVERIFY(!isGrown({{"grown", false}}, "crumpet-bigscreen"));
        QVERIFY(!isGrown({{"grown", false}}, ""));
        QVERIFY(isGrown({{"grown", true}}, "crumpet-bigscreen"));
        QVERIFY(isGrown({}, "KDE")); // Plasma Bigscreen has no children.
    }
    void theDoorOpensForGrownUps()
    {
        bool grown = false;
        Door door([&grown] { return grown; });
        door.setProperty("pages", QStringList{"sound", "network"});
        QStringList asked;
        connect(&door, &Door::asked, this, [&asked](const QString &what) { asked << what; });
        QVERIFY(!door.Open("sound"));
        door.setProperty("apps", QStringList{"io.github.oncrumpet.market"});
        QVERIFY(!door.Open("io.github.oncrumpet.market"));
        QCOMPARE(door.State()["apps"].toStringList(), QStringList());
        QCOMPARE(door.State()["pages"].toStringList(), QStringList());
        QCOMPARE(asked, QStringList());
        grown = true;
        QVERIFY(door.Open("sound"));
        QVERIFY(!door.Open("cellar"));
        QVERIFY(door.Open("io.github.oncrumpet.market"));
        QCOMPARE(asked, QStringList({"sound", "io.github.oncrumpet.market"}));
        QCOMPARE(door.State()["pages"].toStringList(), QStringList({"sound", "network"}));
        // Not what the home screen does not show, such as the change to another one.
        QVERIFY(!door.Open("io.github.oncrumpet.home.try"));
        // Somebody types a PIN.
        door.setProperty("busy", true);
        QVERIFY(!door.Open("sound"));
        QCOMPARE(asked.size(), 2);
    }
    /// Help and the home screen as two programs, and the home screen is the slower one.
    void helpFindsTheHomeScreen()
    {
        QTemporaryDir folder;
        qputenv("XDG_SESSION_DESKTOP", "crumpet-bigscreen");
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("There are no answers"));
        Help help(folder.path());
        QSignalSpy refused(&help, &Help::couldNotOpen);
        help.open("sound");
        QVERIFY(refused.wait());
        QVERIFY(!help.grown());
        QProcess home;
        home.start(QCoreApplication::applicationFilePath(), {"home"});
        QTRY_VERIFY_WITH_TIMEOUT(help.grown(), 30000);
        QCOMPARE(help.pages(), QStringList{"sound"});
        QCOMPARE(help.apps(), QStringList{"io.github.oncrumpet.market"});
        help.open("cellar");
        QVERIFY(refused.wait());
        QByteArray said;
        connect(&home, &QProcess::readyReadStandardOutput, &home, [&] { said += home.readAllStandardOutput(); });
        help.open("sound");
        QTRY_VERIFY_WITH_TIMEOUT(said.contains("asked for sound"), 30000);
        home.kill();
        home.waitForFinished();
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (app.arguments().value(1) == "home") {
        Door door([] { return true; });
        door.setProperty("pages", QStringList{"sound"});
        door.setProperty("apps", QStringList{"io.github.oncrumpet.market"});
        QObject::connect(&door, &Door::asked, [](const QString &what) { QTextStream(stdout) << "asked for " << what << Qt::endl; });
        door.open();
        return app.exec();
    }
    HelpTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "help.moc"
