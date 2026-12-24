#include "../../src/door.h"
#include "../src/help.h"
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
        QVERIFY(!door.Open("io.github.oncrumpet.market"));
        QCOMPARE(door.State()["pages"].toStringList(), QStringList());
        QCOMPARE(asked, QStringList());
        grown = true;
        QVERIFY(door.Open("sound"));
        QVERIFY(!door.Open("cellar"));
        QVERIFY(door.Open("io.github.oncrumpet.market"));
        QCOMPARE(asked, QStringList({"sound", "io.github.oncrumpet.market"}));
        QCOMPARE(door.State()["pages"].toStringList(), QStringList({"sound", "network"}));
    }
};
QTEST_GUILESS_MAIN(HelpTest)
#include "help.moc"
