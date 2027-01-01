// A screen that lights up at the cheek hangs up by itself. One that stays dark leaves nobody a way to hang up.
#include "ear.h"
#include <QTest>

using namespace std::chrono_literals;

class EarTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void aCallAtTheEar()
    {
        Ear ear;
        QVERIFY(!ear.wanted());
        QCOMPARE(ear.talking(true, 0s), Ear::Nothing);
        QVERIFY(ear.wanted());
        QCOMPARE(ear.near(false, 0s), Ear::Nothing);
        QCOMPARE(ear.near(true, 0s), Ear::Off);
        QCOMPARE(ear.screen(false, 1s), Ear::Nothing);
        QCOMPARE(ear.near(false, 0s), Ear::On);
        QCOMPARE(ear.screen(true, 2s), Ear::Nothing);
        QCOMPARE(ear.near(true, 0s), Ear::Off);
        QCOMPARE(ear.near(false, 0s), Ear::On);
        QCOMPARE(ear.talking(false, 9s), Ear::Nothing);
        QVERIFY(!ear.wanted());
    }
    void nothingWithoutACall()
    {
        Ear ear;
        QCOMPARE(ear.near(true, 0s), Ear::Nothing);
        QCOMPARE(ear.near(false, 0s), Ear::Nothing);
        ear.rings(0s);
        QCOMPARE(ear.near(true, 0s), Ear::Nothing);
        QVERIFY(!ear.wanted());
    }
    void nearAsItBegins()
    {
        Ear ear;
        ear.talking(true, 0s);
        QCOMPARE(ear.near(true, 0s), Ear::Off); // the first thing the sensor says
    }
    void theLoudspeaker()
    {
        Ear ear;
        ear.talking(true, 0s);
        QCOMPARE(ear.near(true, 0s), Ear::Off);
        QCOMPARE(ear.loud(true, 1s), Ear::On);
        QVERIFY(!ear.wanted());
        QCOMPARE(ear.near(false, 0s), Ear::Nothing);
        QCOMPARE(ear.near(true, 0s), Ear::Nothing);
        QCOMPARE(ear.loud(false, 2s), Ear::Off);
    }
    void theOtherSideHangsUp()
    {
        Ear ear;
        ear.talking(true, 0s);
        ear.near(true, 0s);
        QCOMPARE(ear.talking(false, 10s), Ear::Nothing); // still at the cheek
        QVERIFY(ear.wanted());
        QCOMPARE(ear.near(false, 0s), Ear::On);
        QVERIFY(!ear.wanted());
        QVERIFY(!ear.due());
    }
    void intoThePocketAfterwards()
    {
        Ear ear;
        ear.talking(true, 0s);
        ear.near(true, 0s);
        ear.talking(false, 10s);
        QVERIFY(ear.due() == 40s);
        ear.later(39s);
        QVERIFY(ear.wanted());
        QCOMPARE(ear.later(40s), Ear::Nothing);
        QVERIFY(!ear.wanted());
        ear.talking(true, 50s);
        QVERIFY(!ear.due());
        QCOMPARE(ear.near(true, 0s), Ear::Off);
    }
    void theButtonLightsIt()
    {
        Ear ear;
        ear.talking(true, 0s);
        ear.near(true, 0s);
        QCOMPARE(ear.screen(true, 5s), Ear::Nothing);
        QCOMPARE(ear.near(true, 0s), Ear::Nothing); // said again
        QCOMPARE(ear.near(false, 0s), Ear::Nothing);
        QCOMPARE(ear.near(true, 0s), Ear::Off);
    }
    void anotherCallAtTheEar()
    {
        Ear ear;
        ear.talking(true, 0s);
        ear.near(true, 0s);
        ear.rings(5s);
        QCOMPARE(ear.screen(true, 6s), Ear::Off);
        QCOMPARE(ear.near(false, 0s), Ear::On);
        ear.near(true, 0s);
        QCOMPARE(ear.screen(true, 9s), Ear::Nothing); // that was the button
    }
    void awayAndBackBeforeTheScreenFollows()
    {
        Ear ear;
        ear.talking(true, 0s);
        ear.near(true, 1000ms);
        ear.screen(false, 1100ms);
        QCOMPARE(ear.near(false, 5000ms), Ear::On);
        QCOMPARE(ear.near(true, 5100ms), Ear::Off);
        QCOMPARE(ear.screen(true, 5300ms), Ear::Nothing); // the "on" from before
        ear.screen(false, 5400ms);
        QCOMPARE(ear.near(false, 9s), Ear::On);
    }
    void theSensorGoesAway()
    {
        Ear ear;
        ear.talking(true, 0s);
        ear.near(true, 0s);
        QCOMPARE(ear.near(std::nullopt, 0s), Ear::On);
        QCOMPARE(ear.near(std::nullopt, 0s), Ear::Nothing);
    }
    void whatItSaidInTheCallBefore()
    {
        Ear ear;
        ear.talking(true, 0s);
        ear.near(true, 0s);
        ear.screen(true, 5s);
        ear.talking(false, 6s);
        QCOMPARE(ear.talking(true, 60s), Ear::Nothing);
        QCOMPARE(ear.near(true, 0s), Ear::Off);
    }
};
QTEST_GUILESS_MAIN(EarTest)
#include "ear.moc"
