// The page on the TV (ui/Main.qml), steered with the keys of a remote.
#include "always.h"
#include "door.h"
#include "guests.h"
#include "kids.h"
#include "stage.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
using namespace Qt::StringLiterals;

/// In place of mpv.
struct Pretend : Player {
    Pretend() : Player(u"keys"_s, {}) { }
    bool begin(const Item &) override { return true; }
    void say(const QJsonArray &) override { }
    using Player::ended;
    void seen()
    {
        hear({{u"event"_s, u"start-file"_s}});
        hear({{u"event"_s, u"playback-restart"_s}});
    }
};

struct Page {
    QTemporaryDir folder;
    QLocalServer family;
    QByteArray who = "grown";
    Kids kids{folder.filePath(u"family"_s)};
    Guests guests{&kids};
    Pretend player;
    Stage stage{&guests, &player, &kids};
    Always always{folder.filePath(u"settings"_s), &kids};
    Door door{&stage, u"Den"_s, u"12345678-aaaa"_s};
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;

    Page()
    {
        family.listen(folder.filePath(u"family"_s));
        QObject::connect(&family, &QLocalServer::newConnection, &family, [this] {
            QLocalSocket *line = family.nextPendingConnection();
            QObject::connect(line, &QLocalSocket::readyRead, line, [this, line] { line->write("{\"who\":\"" + who + "\",\"children\":[]}\n"); });
        });
        for (const auto &[name, what] : {std::pair<QString, QObject *>{u"door"_s, &door}, {u"guests"_s, &guests}, {u"stage"_s, &stage}, {u"always"_s, &always}})
            engine.rootContext()->setContextProperty(name, what);
        engine.load(QUrl::fromLocalFile(QStringLiteral(HERE "/ui/Main.qml")));
        window = engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        Q_ASSERT(window);
    }
    void open()
    {
        window->show();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
    }
    /// What can be seen, and which button OK would press.
    QStringList texts() const
    {
        QStringList all;
        look(window->contentItem(), [&](const QQuickItem *item) {
            if (const QString text = item->property("text").toString(); !text.isEmpty() && item->metaObject()->indexOfProperty("chosen") < 0)
                all << text;
        });
        return all;
    }
    bool shows(const QString &part) const { return !texts().filter(part).isEmpty(); }
    QString chosen() const
    {
        QStringList all;
        look(window->contentItem(), [&](const QQuickItem *item) {
            if (item->property("chosen").toBool())
                all << item->property("text").toString();
        });
        return all.join(u'|');
    }
    static void look(const QQuickItem *item, const std::function<void(const QQuickItem *)> &at)
    {
        if (!item->isVisible())
            return;
        at(item);
        for (const QQuickItem *child : item->childItems())
            look(child, at);
    }
    void press(Qt::Key key) { QTest::keyClick(window, key); }
    bool is(const char *what) const { return window->property(what).toBool(); }
    /// A question takes no answer until someone can have seen it.
    void read() { QTRY_VERIFY(!is("early")); }
    void ask(const QString &from = u"192.0.2.7"_s)
    {
        Item film;
        film.url = QUrl(u"http://192.0.2.7/film.mp4"_s);
        stage.show({QHostAddress(from), u"Priya's phone"_s}, {film}, 0, [](const QString &) { });
    }
};

// A part of what each of the four looks says, and none of the others.
static const auto howTo = u"Android phone"_s, offer = u"always find this TV?"_s, question = u"Priya's phone wants to show"_s, loading = u"Loading what Priya's phone sent"_s;
static const auto ready = u"Also be ready when this page is closed"_s, askAgain = u"Ask again about everyone who was allowed"_s;

class Pages : public QObject
{
    Q_OBJECT
    /// Exactly this one of the four can be seen, and OK would press that button.
    static void sees(const Page &page, const QString &what, const QString &chosen)
    {
        for (const QString &one : {howTo, offer, question, loading})
            QVERIFY2(page.shows(one) == (one == what), qPrintable(one + u" in "_s + page.texts().join(u'\n')));
        QCOMPARE(page.chosen(), chosen);
    }
    /// Opened by a grown-up, whom the family's service has named by now.
    static void opened(Page &page)
    {
        page.open();
        QTRY_VERIFY(page.always.open());
        page.read();
        sees(page, howTo, ready);
    }
    /// Whatever the family's service was asked before this has its answer too.
    static void answered(Page &page)
    {
        QSignalSpy known(&page.always, &Always::changed);
        page.always.look();
        QTRY_VERIFY(!known.isEmpty());
    }
    static void allowed(Page &page)
    {
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        sees(page, question, u"Allow"_s);
        page.read();
        page.press(Qt::Key_Return);
        if (page.always.open()) {
            sees(page, offer, u"Yes, always"_s);
            page.read();
            page.press(Qt::Key_Right);
            page.press(Qt::Key_Return);
        }
        QTRY_VERIFY(page.is("loading"));
        sees(page, loading, {});
    }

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
        opened(page);
        page.press(Qt::Key_Escape);
        sees(page, offer, u"Yes, always"_s);
        QVERIFY(page.window->isVisible());
        QVERIFY(!page.always.on());
        // Holding Back must not run through it.
        QKeyEvent held(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier, {}, true);
        page.read();
        QCoreApplication::sendEvent(page.window, &held);
        QVERIFY(page.window->isVisible());
        for (const Qt::Key key : keys) {
            page.press(key);
            if (key == Qt::Key_Right)
                sees(page, offer, u"No, only then"_s);
        }
        QVERIFY(!page.window->isVisible());
        QTRY_VERIFY(!page.always.open());
        QCOMPARE(page.always.on(), on);
        // Never again.
        page.open();
        sees(page, howTo, ready);
        // Until it is known who is there, nobody is asked. So that must not be the reason.
        answered(page);
        page.press(Qt::Key_Escape);
        QVERIFY(!page.window->isVisible());
        QCOMPARE(page.always.on(), on);
    }

    /// Pressed on as the question came up: nobody has read it.
    void tooEarly()
    {
        Page page;
        opened(page);
        page.press(Qt::Key_Escape);
        page.press(Qt::Key_Return);
        sees(page, offer, u"Yes, always"_s);
        QVERIFY(!page.always.on());
        page.press(Qt::Key_Escape);
        QVERIFY(!page.window->isVisible());
        QVERIFY(!page.always.on());
        opened(page);
        page.press(Qt::Key_Escape);
        sees(page, offer, u"Yes, always"_s);
    }

    void notAsked_data()
    {
        QTest::addColumn<QByteArray>("who");
        QTest::newRow("a child") << QByteArray("Mia");
        QTest::newRow("whoever used the switch") << QByteArray("grown");
    }
    void notAsked()
    {
        QFETCH(QByteArray, who);
        Page page;
        page.who = who;
        QVERIFY(!page.always.open()); // Not known yet.
        QSignalSpy known(&page.always, &Always::changed);
        page.open();
        QTRY_VERIFY(!known.isEmpty());
        if (who == "grown") {
            page.read();
            page.press(Qt::Key_Return);
            QTRY_VERIFY(page.always.on());
            page.press(Qt::Key_Return);
            QTRY_VERIFY(!page.always.on());
        }
        page.press(Qt::Key_Escape);
        QVERIFY(!page.window->isVisible());
        QVERIFY(!page.always.on());
    }

    /// Someone who wants to show something goes first, and OK then answers only that.
    void guestComesBetween()
    {
        Page page;
        opened(page);
        page.press(Qt::Key_Escape);
        page.read();
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        page.press(Qt::Key_Return);
        answered(page);
        sees(page, question, u"Allow"_s); // It has just come up.
        page.read();
        page.press(Qt::Key_Right);
        page.press(Qt::Key_Return);
        QVERIFY(page.guests.asking().isEmpty()); // A no needs no second question.
        QCOMPARE(page.guests.allowed(), 0);
        QVERIFY(!page.always.on());
    }

    /// Who said yes is asked whether phones may always find the TV, before the film comes. Most leave
    /// a film with Home, and would never see it.
    void asksOnceAfterAllow_data()
    {
        QTest::addColumn<bool>("on");
        QTest::newRow("yes") << true;
        QTest::newRow("no") << false;
    }
    void asksOnceAfterAllow()
    {
        QFETCH(bool, on);
        Page page;
        opened(page);
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        page.read();
        page.press(Qt::Key_Return);
        sees(page, offer, u"Yes, always"_s);
        // Pressed twice: it has not been read, and nobody is let in yet.
        page.press(Qt::Key_Return);
        answered(page);
        sees(page, offer, u"Yes, always"_s);
        QCOMPARE(page.guests.allowed(), 0);
        QVERIFY(!page.always.on() && !page.stage.busy());
        // Back leads to the question before, where a no is still possible.
        page.press(Qt::Key_Escape);
        sees(page, question, u"Allow"_s);
        page.read();
        page.press(Qt::Key_Return);
        page.read();
        if (!on)
            page.press(Qt::Key_Right);
        page.press(Qt::Key_Return);
        page.press(Qt::Key_Return);
        QTRY_VERIFY(page.is("loading"));
        sees(page, loading, {});
        QVERIFY(page.window->isVisible());
        QCOMPARE(page.always.on(), on);
        QCOMPARE(page.guests.allowed(), 1);
        // Never again, neither for the next one nor when the page is closed.
        page.player.ended(Player::endedByHand);
        page.ask(u"192.0.2.8"_s);
        QTRY_VERIFY(page.is("asked"));
        page.read();
        page.press(Qt::Key_Return);
        QTRY_VERIFY(page.is("loading"));
        page.player.ended(Player::endedByHand);
        page.press(Qt::Key_Escape);
        QVERIFY(!page.window->isVisible());
    }

    /// The yes was for one address. Whoever comes in its place has to be asked about.
    void anotherAfterAllow()
    {
        Page page;
        opened(page);
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        page.read();
        page.press(Qt::Key_Return);
        sees(page, offer, u"Yes, always"_s);
        page.read();
        page.guests.forget(); // The network changed, or it took too long.
        sees(page, howTo, ready);
        page.ask(u"192.0.2.8"_s);
        QTRY_VERIFY(page.is("asked"));
        sees(page, question, u"Allow"_s);
        page.press(Qt::Key_Return);
        answered(page);
        QCOMPARE(page.guests.allowed(), 0);
        QVERIFY(!page.always.on());
    }

    /// One who may already sends something meanwhile. The question about the new one comes back.
    void allowedOneBetween()
    {
        Page page;
        opened(page);
        page.ask(u"192.0.2.8"_s);
        QTRY_VERIFY(page.is("asked"));
        page.guests.answer(true);
        QTRY_VERIFY(page.is("loading"));
        page.player.ended(Player::endedByHand);
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        page.read();
        page.press(Qt::Key_Return);
        sees(page, offer, u"Yes, always"_s);
        page.ask(u"192.0.2.8"_s);
        QTRY_VERIFY(page.stage.busy());
        sees(page, question, u"Allow"_s);
        QCOMPARE(page.guests.allowed(), 1);
    }

    /// A child took the TV while the second question was up.
    void childAfterAllow()
    {
        Page page;
        opened(page);
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        page.read();
        page.press(Qt::Key_Return);
        page.read();
        page.who = "Mia";
        page.press(Qt::Key_Return);
        answered(page);
        QCOMPARE(page.guests.allowed(), 0);
        QVERIFY(!page.stage.busy());
        QVERIFY(!page.always.on());
        // Nor was it decided for the grown-ups.
        page.who = "grown";
        answered(page);
        QVERIFY(page.always.open());
    }

    /// Someone closes the page, a phone comes in between, and the question has its answer by the way.
    void notTwice()
    {
        Page page;
        opened(page);
        page.press(Qt::Key_Escape);
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        for (int i = 0; i < 2; ++i) {
            page.read();
            page.press(Qt::Key_Return);
        }
        QTRY_VERIFY(page.is("loading"));
        page.player.seen();
        page.player.ended(Player::endedByHand);
        sees(page, howTo, ready);
    }

    /// The phone gave up, or the time was nearly over, while someone reads the second question.
    void readsSlowly()
    {
        Page page;
        opened(page);
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        auto *fades = page.guests.findChild<QTimer *>(u"fades"_s);
        // It still waits, and someone goes to the second question and back.
        page.read();
        page.press(Qt::Key_Return);
        page.press(Qt::Key_Escape);
        sees(page, question, u"Allow"_s);
        QVERIFY(!fades->isActive());
        page.guests.withdraw(QHostAddress(u"192.0.2.7"_s));
        QVERIFY(fades->isActive());
        auto *waits = page.guests.findChild<QTimer *>(u"waits"_s);
        page.read();
        const int left = waits->remainingTime();
        page.press(Qt::Key_Return);
        QVERIFY(!fades->isActive());
        QVERIFY(waits->remainingTime() > left);
        // It gives up once more, now that they said yes.
        page.guests.withdraw(QHostAddress(u"192.0.2.7"_s));
        QVERIFY(!fades->isActive());
        // Back to the first question, which nobody has said yes to: it must not keep others waiting.
        page.press(Qt::Key_Escape);
        sees(page, question, u"Allow"_s);
        QVERIFY(fades->isActive());
        page.read();
        page.press(Qt::Key_Return);
        QVERIFY(!fades->isActive());
        page.read();
        page.press(Qt::Key_Return);
        QTRY_COMPARE(page.guests.allowed(), 1);
        // There is nothing to show any more, and the question had its answer.
        sees(page, howTo, ready);
        QVERIFY(page.always.on());
        // One who gives up before anyone said yes goes away soon, as ever.
        page.ask(u"192.0.2.9"_s);
        QTRY_VERIFY(page.is("asked"));
        page.guests.withdraw(QHostAddress(u"192.0.2.9"_s));
        QVERIFY(page.guests.findChild<QTimer *>(u"fades"_s)->isActive());
    }

    /// The film of someone else is coming, and would hide a second question.
    void whileAnotherLoads()
    {
        Page page;
        opened(page);
        page.ask(u"192.0.2.8"_s);
        QTRY_VERIFY(page.is("asked"));
        page.guests.answer(true);
        QTRY_VERIFY(page.is("loading"));
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        page.read();
        page.press(Qt::Key_Return);
        QTRY_COMPARE(page.guests.allowed(), 2);
        sees(page, loading, {});
    }

    /// The same where nothing comes after the answer that would clear it.
    void notTwiceWithoutFilm()
    {
        Page page;
        opened(page);
        page.press(Qt::Key_Escape);
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        page.guests.withdraw(QHostAddress(u"192.0.2.7"_s));
        for (int i = 0; i < 2; ++i) {
            page.read();
            page.press(Qt::Key_Return);
        }
        QTRY_COMPARE(page.guests.allowed(), 1);
        sees(page, howTo, ready);
    }

    /// Closed in the middle of it, which says nothing about the phone.
    void closedAfterAllow()
    {
        Page page;
        opened(page);
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        page.read();
        page.press(Qt::Key_Return);
        sees(page, offer, u"Yes, always"_s);
        page.window->hide();
        page.open();
        sees(page, question, u"Allow"_s);
        QCOMPARE(page.guests.allowed(), 0);
    }

    /// OK to hurry the film does nothing, also when it hits the page that comes after.
    void whileLoading()
    {
        Page page;
        opened(page);
        allowed(page);
        page.read();
        page.press(Qt::Key_Return);
        sees(page, loading, {});
        QVERIFY(!page.always.on());
        page.player.ended(1);
        QVERIFY(page.shows(u"could not be shown"_s));
        page.press(Qt::Key_Return);
        QVERIFY(!page.always.on());
        page.read();
        page.press(Qt::Key_Return);
        QTRY_VERIFY(page.always.on());
    }
    void backWhileLoading()
    {
        Page page;
        opened(page);
        allowed(page);
        page.press(Qt::Key_Down);
        page.press(Qt::Key_Escape);
        QVERIFY(!page.stage.busy());
        QVERIFY(page.window->isVisible());
        sees(page, howTo, askAgain);
        QVERIFY(!page.shows(u"could not be shown"_s));
        QCOMPARE(page.guests.allowed(), 1);
    }

    /// Someone who was let in and sends again and again can still be shown out.
    void shownOutWhileLoading()
    {
        Page page;
        opened(page);
        allowed(page);
        page.press(Qt::Key_Down);
        sees(page, loading, askAgain);
        page.press(Qt::Key_Return);
        QCOMPARE(page.guests.allowed(), 0);
        QVERIFY(!page.stage.busy());
        page.ask();
        QTRY_VERIFY(page.is("asked"));
    }
    /// The answer to a question is only that, whatever was chosen on the page below.
    void questionOverTheButton()
    {
        Page page;
        opened(page);
        allowed(page);
        page.press(Qt::Key_Down);
        page.ask(u"192.0.2.8"_s);
        QTRY_VERIFY(page.is("asked"));
        page.read();
        page.press(Qt::Key_Return);
        QTRY_VERIFY(page.is("loading"));
        QCOMPARE(page.guests.allowed(), 2);
        // Once more, to hurry the film.
        page.press(Qt::Key_Return);
        QCOMPARE(page.guests.allowed(), 2);
    }
    /// Its film ends or fails at once, and the next is there before anyone can press anything.
    void shownOutBetween()
    {
        Page page;
        opened(page);
        allowed(page);
        page.press(Qt::Key_Down);
        for (const int code : {1, Player::endedByHand}) {
            page.player.ended(code);
            sees(page, howTo, askAgain);
            page.ask();
            QTRY_VERIFY(page.is("loading"));
            sees(page, loading, askAgain);
        }
        page.player.ended(1);
        QVERIFY(page.is("early"));
        page.press(Qt::Key_Return);
        QCOMPARE(page.guests.allowed(), 0);
        QVERIFY(!page.always.on());
    }
};
QTEST_MAIN(Pages)
#include "page.moc"
