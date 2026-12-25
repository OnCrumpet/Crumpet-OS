// The page on the TV (ui/Main.qml), steered with the keys of a remote.
#include "always.h"
#include "door.h"
#include "guests.h"
#include "kids.h"
#include "stage.h"
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
using namespace Qt::StringLiterals;

/// In place of mpv.
struct Pretend : Player {
    Pretend() : Player(u"keys"_s, {}) { }
    bool begin(const Item &) override { return true; }
    void say(const QJsonArray &) override { }
};

struct Page {
    QTemporaryDir folder;
    Kids kids{folder.filePath(u"nobody"_s)};
    Guests guests{&kids};
    Pretend player;
    Stage stage{&guests, &player, &kids};
    Always always{folder.filePath(u"settings"_s)};
    Door door{&stage, u"Den"_s, u"12345678-aaaa"_s};
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;

    Page()
    {
        always.setChild(false);
        for (const auto &[name, what] : {std::pair<QString, QObject *>{u"door"_s, &door}, {u"guests"_s, &guests}, {u"stage"_s, &stage}, {u"always"_s, &always}})
            engine.rootContext()->setContextProperty(name, what);
        engine.load(QUrl::fromLocalFile(QStringLiteral(HERE "/ui/Main.qml")));
        window = engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        Q_ASSERT(window);
        open();
    }
    void open()
    {
        window->show();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
    }
    void press(Qt::Key key) { QTest::keyClick(window, key); }
    bool is(const char *what) const { return window->property(what).toBool(); }
    /// A question takes no answer until someone can have seen it.
    void read() { QTRY_VERIFY(!is("early")); }
    void ask()
    {
        Item film;
        film.url = QUrl(u"http://192.0.2.7/film.mp4"_s);
        stage.show({QHostAddress(u"192.0.2.7"_s), u"Priya's phone"_s}, {film}, 0, [](const QString &) { });
    }
};

class Pages : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void asksOnceWhenClosed_data()
    {
        QTest::addColumn<QList<Qt::Key>>("keys");
        QTest::addColumn<bool>("on");
        QTest::newRow("yes") << QList{Qt::Key_Return} << true;
        QTest::newRow("no") << QList{Qt::Key_Right, Qt::Key_Return} << false;
        QTest::newRow("back") << QList{Qt::Key_Escape} << false;
    }
    void asksOnceWhenClosed()
    {
        QFETCH(QList<Qt::Key>, keys);
        QFETCH(bool, on);
        Page page;
        page.press(Qt::Key_Escape);
        QVERIFY(page.is("offers"));
        QVERIFY(page.window->isVisible());
        QVERIFY(!page.always.on());
        page.read();
        for (const Qt::Key key : keys)
            page.press(key);
        QVERIFY(!page.window->isVisible());
        QCOMPARE(page.always.on(), on);
        // Never again.
        page.open();
        QVERIFY(!page.is("offers"));
        page.press(Qt::Key_Escape);
        QVERIFY(!page.window->isVisible());
        QCOMPARE(page.always.on(), on);
    }

    /// Pressed on as the question came up: nobody has read it.
    void tooEarly()
    {
        Page page;
        page.press(Qt::Key_Escape);
        page.press(Qt::Key_Return);
        QVERIFY(page.is("offers"));
        QVERIFY(!page.always.on());
        page.press(Qt::Key_Escape);
        QVERIFY(!page.window->isVisible());
        QVERIFY(!page.always.on());
        page.open();
        page.press(Qt::Key_Escape);
        QVERIFY(page.is("offers"));
    }

    void notAsked_data()
    {
        QTest::addColumn<bool>("child");
        QTest::newRow("a child") << true;
        QTest::newRow("whoever used the switch") << false;
    }
    void notAsked()
    {
        QFETCH(bool, child);
        Page page;
        if (child) {
            page.always.setChild(true);
        } else {
            page.press(Qt::Key_Return);
            QVERIFY(page.always.on());
            page.press(Qt::Key_Return);
            QVERIFY(!page.always.on());
        }
        page.press(Qt::Key_Escape);
        QVERIFY(!page.window->isVisible());
        QVERIFY(!page.always.on());
    }

    /// Someone who wants to show something goes first, and OK then answers only that.
    void guestComesBetween()
    {
        Page page;
        page.press(Qt::Key_Escape);
        page.read();
        page.ask();
        QVERIFY(page.is("asked"));
        QVERIFY(!page.is("offers"));
        page.press(Qt::Key_Return);
        QVERIFY(page.is("asked")); // It has just come up.
        page.read();
        page.press(Qt::Key_Return);
        QVERIFY(!page.is("asked"));
        QVERIFY(!page.always.on());
        QCOMPARE(page.guests.allowed(), 1);
        // The film is on its way, and the page says so. OK does nothing there.
        QVERIFY(page.is("loading"));
        page.press(Qt::Key_Return);
        QVERIFY(!page.always.on());
        page.press(Qt::Key_Escape);
        QVERIFY(!page.stage.busy());
        QVERIFY(page.window->isVisible());
        QVERIFY(!page.is("loading"));
    }
};
QTEST_MAIN(Pages)
#include "page.moc"
