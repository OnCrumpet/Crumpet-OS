#include "../src/steps.h"
#include <QTest>

/// Answers as Qt's player does: with the first picture that has not ended at that moment.
struct Film {
    QList<QPair<qint64, qint64>> pictures;
    Steps steps;
    qint64 duration;
    int now = 0, asked = 0;
    Film(const QList<QPair<qint64, qint64>> &all) : pictures(all), duration(all.last().second / 1000)
    {
        QObject::connect(&steps, &Steps::go, &steps, [this](qint64 place) {
            ++asked;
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
    void aHeldKeyWaitsForThePicture()
    {
        Film film({{0, 40000}, {40000, 80000}, {80000, 120000}, {120000, 160000}});
        for (int i = 0; i < 5; ++i)
            film.steps.step(1, film.duration);
        QCOMPARE(film.step(1), 1);
        QCOMPARE(film.asked, 1);
    }
};
QTEST_GUILESS_MAIN(StepsTest)
#include "steps.moc"
