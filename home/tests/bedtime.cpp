// The sleep timer, with a clock that the test moves.
#include "../src/bedtime.h"
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class BedtimeTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    qint64 m_now = 5'000'000;
    QString file() const { return m_dir.filePath(u"bedtime"_s); }
    std::function<qint64()> clock() { return [this] { return m_now; }; }
    void later(Bedtime &timer, int seconds) { m_now += seconds * 1000LL; timer.look(); }
private Q_SLOTS:
    void cleanup() { QFile::remove(file()); }
    void countsAndEnds()
    {
        Bedtime timer(file(), clock());
        QSignalSpy over(&timer, &Bedtime::over), changed(&timer, &Bedtime::changed);
        QCOMPARE(timer.left(), 0);
        timer.set(30);
        QCOMPARE(timer.left(), 30);
        changed.clear();
        later(timer, 1);
        QCOMPARE(timer.left(), 30);
        QCOMPARE(changed.count(), 0); // The menu is not made anew each second.
        later(timer, 60);
        QCOMPARE(timer.left(), 29);
        QCOMPARE(changed.count(), 1);
        QVERIFY(!timer.soon());
        later(timer, 29 * 60 - 61);
        QVERIFY(timer.soon());
        QCOMPARE(over.count(), 0);
        later(timer, 59);
        QCOMPARE(over.count(), 0);
        later(timer, 1);
        QCOMPARE(over.count(), 1);
        QCOMPARE(timer.chosen(), 0);
        later(timer, 3600);
        QCOMPARE(over.count(), 1);
    }
    void moreTimeInTheLastMinute()
    {
        Bedtime timer(file(), clock());
        QSignalSpy over(&timer, &Bedtime::over);
        timer.set(15);
        later(timer, 15 * 60 - 20);
        QVERIFY(timer.soon());
        timer.set(30);
        QVERIFY(!timer.soon());
        later(timer, 60);
        QCOMPARE(over.count(), 0);
        timer.set(0);
        later(timer, 3600);
        QCOMPARE(over.count(), 0);
    }
    // It rings in the last minute: nobody heard an alarm from a TV that is off.
    void waitsForWhatRings()
    {
        Bedtime timer(file(), clock());
        QSignalSpy over(&timer, &Bedtime::over);
        timer.set(15);
        later(timer, 15 * 60 - 20);
        timer.setWaits(true);
        QVERIFY(!timer.soon());
        later(timer, 20 * 60);
        QCOMPARE(over.count(), 0);
        timer.setWaits(false);
        // Also if it was to ring again in five minutes: nobody is asked before that.
        later(timer, 5 * 60 + 30);
        QVERIFY(!timer.soon());
        later(timer, 60);
        QVERIFY(timer.soon());
        QCOMPARE(over.count(), 0);
        later(timer, 30);
        QCOMPARE(over.count(), 1);
    }
    // The home screen stopped and was started again.
    void isKept()
    {
        { Bedtime timer(file(), clock()); timer.set(45); }
        m_now += 10 * 60000;
        {
            Bedtime timer(file(), clock());
            QCOMPARE(timer.chosen(), 45);
            QCOMPARE(timer.left(), 35);
            timer.set(0);
        }
        QVERIFY(!QFile::exists(file()));
        QCOMPARE(Bedtime(file(), clock()).chosen(), 0);
    }
    void isNotKeptPastItsEnd()
    {
        { Bedtime timer(file(), clock()); timer.set(15); }
        m_now += 16 * 60000;
        QCOMPARE(Bedtime(file(), clock()).chosen(), 0);
    }
    void damagedFiles()
    {
        const QByteArray soon = QByteArray::number(m_now + 100000);
        for (const QByteArray &what : QList<QByteArray>{"", "30", "x " + soon, "30 99999999999999999", "-5 " + soon, "30 " + soon + " 2"}) {
            QFile kept(file());
            QVERIFY(kept.open(QIODevice::WriteOnly));
            kept.write(what);
            kept.close();
            QCOMPARE(Bedtime(file(), clock()).chosen(), 0);
        }
    }
};
QTEST_GUILESS_MAIN(BedtimeTest)
#include "bedtime.moc"
