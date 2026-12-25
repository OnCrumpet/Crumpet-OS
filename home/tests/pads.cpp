// A direction that is held repeats, and one short press never does.
#include "../src/pads.h"
#include <QKeyEvent>
#include <QTest>
#include <QThread>
#include <QTimer>

class Menu : public QWindow
{
public:
    int first = 0, again = 0;
    quint64 at = 0;

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        ++(event->isAutoRepeat() ? again : first);
        at = event->timestamp();
    }
};

class PadsTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void held()
    {
        Menu menu;
        Pads pads(false);
        pads.setMenu(&menu);
        pads.send(Qt::Key_Down, true, 1234);
        QTRY_COMPARE(menu.first, 1);
        QCOMPARE(menu.at, quint64(1234));
        QTRY_VERIFY(menu.again >= 2);
        pads.send(Qt::Key_Down, false);
        QCoreApplication::processEvents();
        const int then = menu.again;
        QTest::qWait(400); // Nothing may come any more.
        QCOMPARE(menu.again, then);
    }
    // The release is there before the program gets to it, and is read after the timer that ran out before it.
    void shortWhileBusy()
    {
        Menu menu;
        Pads pads(false);
        pads.setMenu(&menu);
        pads.send(Qt::Key_Down, true);
        QTimer::singleShot(700, &pads, [&pads] { pads.send(Qt::Key_Down, false); });
        QThread::msleep(900);
        QTest::qWait(400);
        QCOMPARE(menu.first, 1);
        QCOMPARE(menu.again, 0);
    }
};

QTEST_MAIN(PadsTest)
#include "pads.moc"
