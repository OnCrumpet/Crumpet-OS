#include "../src/steps.h"
#include <QSignalSpy>
#include <QTest>

/// Answers as Qt's player does: with the first picture that has not ended at that moment. With sound
/// that goes on after the last picture, it shows nothing then.
struct Film {
    QList<QPair<qint64, qint64>> pictures;
    Steps steps;
    qint64 duration;
    int now = 0, asked = 0;
    bool sound = false;
    Film(const QList<QPair<qint64, qint64>> &all) : pictures(all), duration(all.last().second / 1000)
    {
        QObject::connect(&steps, &Steps::go, &steps, [this](qint64 place) {
            ++asked;
            if (sound && place * 1000 > pictures.last().second) {
                now = -1;
                steps.nothing();
                return;
            }
            now = 0;
            while (now < pictures.size() - 1 && pictures[now].second < place * 1000)
                ++now;
            steps.shown(pictures[now].first, pictures[now].second);
        }, Qt::QueuedConnection);
        steps.shown(pictures[0].first, pictures[0].second);
    }
    int step(int by)
    {
        steps.step(by, duration);
        return settle();
    }
    int settle()
    {
        for (int i = 0; i < 20; ++i)
            QCoreApplication::processEvents();
        return now;
    }
};

class StepsTest : public QObject
{
    Q_OBJECT
    static void everyPicture(const QList<QPair<qint64, qint64>> &pictures)
    {
        Film film(pictures);
        for (int i = 1; i < pictures.size(); ++i)
            QCOMPARE(film.step(1), i);
        QCOMPARE(film.step(1), pictures.size() - 1);
        for (int i = pictures.size() - 2; i >= 0; --i)
            QCOMPARE(film.step(-1), i);
        QCOMPARE(film.step(-1), 0);
        QCOMPARE(film.step(1), 1);
    }
private Q_SLOTS:
    void ofEqualLength() { everyPicture({{0, 33333}, {33333, 66667}, {66667, 100000}, {100000, 133333}}); }
    void asAPhoneMakesThem() { everyPicture({{0, 16667}, {16667, 50000}, {50000, 650000}, {650000, 658333}, {658333, 700000}}); }
    void withGapsBetween() { everyPicture({{0, 20000}, {60000, 80000}, {300000, 320000}, {340000, 360000}}); }
    void theLastOneAtTheVeryEnd()
    {
        Film film({{0, 33333}, {33333, 66667}, {66667, 100000}});
        film.duration = 66;
        QCOMPARE(film.step(1), 1);
        QCOMPARE(film.step(1), 2);
        QCOMPARE(film.step(1), 2);
    }
    void soundAfterTheLastOne()
    {
        Film film({{0, 40000}, {40000, 80000}, {80000, 120000}});
        film.sound = true;
        film.duration = 2000;
        film.step(1);
        QCOMPARE(film.step(1), 2);
        QCOMPARE(film.step(1), 2); // Not empty, and only tried once.
        const int asked = film.asked;
        QCOMPARE(film.step(1), 2);
        QCOMPARE(film.asked, asked);
        QCOMPARE(film.step(-1), 1);
        QCOMPARE(film.step(1), 2);
    }
    void aFilmInWhichBackLeadsForwards()
    {
        Steps steps;
        QSignalSpy lost(&steps, &Steps::lost), go(&steps, &Steps::go);
        steps.shown(5765000, 5805000);
        steps.step(-1, 20000);
        QCOMPARE(go.size(), 1);
        steps.shown(6245000, 6285000);
        QCOMPARE(lost.size(), 1);
    }
    void filmsThatQtSearchesBadly()
    {
        QByteArray packets(200, 'x');
        QVERIFY(Steps::finds(packets));
        packets[0] = packets[188] = 0x47;
        QVERIFY(!Steps::finds(packets));
        packets[0] = packets[188] = 'x';
        packets[4] = packets[196] = 0x47;
        QVERIFY(!Steps::finds(packets));
        QVERIFY(!Steps::finds(QByteArrayView("\0\0\1\xba and more", 13)));
        QVERIFY(!Steps::finds(QByteArrayView("\0\0\1\xb3 and more", 13)));
        QVERIFY(Steps::finds(QByteArrayView("\0\0\0\x20" "ftypisom", 12)));
        QVERIFY(Steps::finds(QByteArrayView("G", 1)));
        QVERIFY(Steps::finds({}));
    }
    void aHeldKeyWaitsForThePicture()
    {
        Film film({{0, 40000}, {40000, 80000}, {80000, 120000}, {120000, 160000}});
        for (int i = 0; i < 5; ++i)
            film.steps.step(1, film.duration, true);
        QCOMPARE(film.settle(), 1);
        QCOMPARE(film.asked, 1);
    }
    void quickPressesAllCount()
    {
        Film film({{0, 40000}, {40000, 80000}, {80000, 120000}, {120000, 160000}, {160000, 200000}});
        for (int i = 0; i < 3; ++i)
            film.steps.step(1, film.duration);
        QCOMPARE(film.settle(), 3);
        film.steps.step(-1, film.duration);
        film.steps.step(-1, film.duration);
        QCOMPARE(film.settle(), 1);
        // Those past the first picture do not come back later.
        for (int i = 0; i < 4; ++i)
            film.steps.step(-1, film.duration);
        QCOMPARE(film.settle(), 0);
        QCOMPARE(film.step(1), 1);
    }
    void noneWaitsForOneThatNeverCame()
    {
        Steps steps;
        QSignalSpy go(&steps, &Steps::go);
        steps.shown(80000, 120000);
        for (int i = 0; i < 3; ++i)
            steps.step(1, 200);
        QCOMPARE(go.size(), 1);
        steps.setPatience(0);
        steps.step(-1, 200);
        QCOMPARE(go.size(), 2);
        steps.shown(40000, 80000);
        QCOMPARE(go.size(), 2);
    }
    void noneWaitsOnceTheFilmGoesOn()
    {
        Film film({{0, 40000}, {40000, 80000}, {80000, 120000}, {120000, 160000}, {160000, 200000}});
        for (int i = 0; i < 3; ++i)
            film.steps.step(1, film.duration);
        film.steps.stop();
        QCOMPARE(film.settle(), 1);
        QCOMPARE(film.step(1), 2);
    }
};
QTEST_GUILESS_MAIN(StepsTest)
#include "steps.moc"
