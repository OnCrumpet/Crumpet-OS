#include "../src/swipe.h"
#include <QTest>

class SwipeTest : public QObject
{
    Q_OBJECT
    /// A finger that goes from the strip to `to` in `ms` and then stays for `stay`.
    static Swipe::Means finger(QPointF to, int ms, int stay = 0)
    {
        Swipe s;
        const QPointF from(195, 840);
        s.begin(from, 0);
        for (int t = 16; t <= ms; t += 16)
            s.move(from + to * t / ms, t);
        return s.end(ms + stay);
    }
private Q_SLOTS:
    void aPushUpwardsLeadsHome()
    {
        QCOMPARE(finger({0, -200}, 150), Swipe::Home);
        QCOMPARE(finger({10, -40}, 80), Swipe::Home); // Short but quick.
        QCOMPARE(finger({-30, -400}, 500), Swipe::Home);
    }
    void restingOpensTheSwitcher()
    {
        QCOMPARE(finger({0, -200}, 300, 200), Swipe::Switcher);
        QCOMPARE(finger({40, -300}, 300, 400), Swipe::Switcher);
        QCOMPARE(finger({0, -40}, 300, 400), Swipe::Nothing); // Not far enough.
    }
    void sidewaysChangesTheApp()
    {
        QCOMPARE(finger({120, -10}, 150), Swipe::Older);
        QCOMPARE(finger({-120, -40}, 150), Swipe::Newer);
        QCOMPARE(finger({30, 0}, 50), Swipe::Older);
        QCOMPARE(finger({100, 0}, 600), Swipe::Older); // Slow and far.
    }
    void aTouchAloneDoesNothing()
    {
        QCOMPARE(finger({0, 0}, 80), Swipe::Nothing);
        QCOMPARE(finger({3, -6}, 80), Swipe::Nothing);
        QCOMPARE(Swipe().end(5), Swipe::Nothing);
    }
    void whoeverTurnsRoundStays()
    {
        Swipe s;
        s.begin({195, 840}, 0);
        s.move({195, 640}, 200);
        s.move({195, 700}, 250);
        s.move({195, 800}, 290);
        QCOMPARE(s.end(295), Swipe::Nothing);
        s.begin({195, 840}, 0);
        s.move({335, 840}, 150);
        s.move({275, 840}, 220);
        QCOMPARE(s.end(225), Swipe::Nothing);
    }
};
QTEST_GUILESS_MAIN(SwipeTest)
#include "swipe.moc"
