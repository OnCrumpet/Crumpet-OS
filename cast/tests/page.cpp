// The page on the TV (ui/Main.qml), steered with the keys of a remote.
#include "always.h"
#include "door.h"
#include "guests.h"
#include "kids.h"
#include "stage.h"
#include "words.h"
#include <QDir>
#include <QFontDatabase>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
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
    QByteArray who = "grown", lent;
    QJsonValue phone;
    bool only = false, keeps = false;
    bool answers = true;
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
            QObject::connect(line, &QLocalSocket::readyRead, line, [this, line] {
                const QJsonObject asked = QJsonDocument::fromJson(line->readLine()).object();
                if (!answers)
                    return;
                if (asked[u"do"] == u"take"_s)
                    phone = asked[u"phone"];
                line->write(QJsonDocument(QJsonObject{{u"who"_s, QString::fromLatin1(who)}, {u"lent"_s, QString::fromLatin1(lent)}, {u"phone"_s, phone}, {u"only"_s, only}, {u"keeps"_s, keeps}}).toJson(QJsonDocument::Compact) + '\n');
            });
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
    void ask(const QString &from = u"192.0.2.7"_s, const QString &name = u"Priya's phone"_s)
    {
        Item film;
        film.url = QUrl(u"http://192.0.2.7/film.mp4"_s);
        stage.show({QHostAddress(from), name}, {film}, 0, [](const QString &) { });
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
        page.always.look();
        QTRY_VERIFY(page.always.looked());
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

    /// Something was shown, and yet nobody has been asked whether the TV is always ready.
    static void shown(Page &page)
    {
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        page.guests.answer(true);
        QTRY_VERIFY(page.stage.busy());
        page.stage.end();
        QTRY_VERIFY(!page.stage.busy());
        QCOMPARE(page.guests.allowed(), 1);
        QVERIFY(page.always.open());
    }

private Q_SLOTS:
    /// There was nothing yet that a phone should find again.
    void onlyHadALook()
    {
        Page page;
        opened(page);
        page.press(Qt::Key_Escape);
        QVERIFY(!page.window->isVisible());
        QVERIFY(page.always.open() && !page.always.on());
    }
    /// The home screen's settings and the first setup write these files (home/src/casting.cpp).
    void followsTheHomeScreensSettings()
    {
        Page page;
        opened(page);
        const auto at = [&](const QString &name) { return page.folder.filePath(u"settings/"_s + name); };
        const auto shown = [&] {
            QStringList all;
            Page::look(page.window->contentItem(), [&](const QQuickItem *item) { if (item->property("text") == ready) all << item->property("state").toString(); });
            all.removeAll(QString()); // Its text is an item of its own.
            return all;
        };
        QCOMPARE(shown(), QStringList{u"Off"_s});
        QVERIFY(QFile(at(u"chosen"_s)).open(QFile::WriteOnly) && QFile(at(u"always"_s)).open(QFile::WriteOnly));
        QTRY_COMPARE(shown(), QStringList{u"On"_s});
        // The app has nothing left to ask.
        QVERIFY(!page.always.open());
        QVERIFY(QFile::remove(at(u"always"_s)));
        QTRY_COMPARE(shown(), QStringList{u"Off"_s});
    }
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
        shown(page);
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
        // Until it is known who is there, nobody is asked. So that must not be the reason.
        answered(page);
        sees(page, howTo, ready);
        page.press(Qt::Key_Escape);
        QVERIFY(!page.window->isVisible());
        QCOMPARE(page.always.on(), on);
    }

    /// Pressed on as the question came up: nobody has read it.
    void tooEarly()
    {
        Page page;
        opened(page);
        shown(page);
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
        opened(page);
        shown(page); // Otherwise nobody would be asked anyway.
        page.window->hide();
        page.who = who;
        page.window->show();
        QVERIFY(!page.always.open()); // Not known yet.
        page.open();
        QTRY_VERIFY(page.always.looked());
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

    /// While a grown-up lets a phone show something to a child, the page says how and changes nothing.
    void aChildsPage()
    {
        Page page;
        page.who = "Mia";
        page.lent = "one";
        page.door.useOnly(QHostAddress::LocalHost);
        page.door.setOpen(true);
        page.open();
        QTRY_VERIFY(page.shows(u"For a grown-up"_s));
        page.read();
        QVERIFY(!page.shows(ready));
        // What to do, with the name to look for, and what comes then.
        QCOMPARE(page.texts().filter(u"Open the film"_s).filter(u"“"_s + page.door.name() + u"”"_s).size(), 1);
        QVERIFY(page.shows(u"a grown-up is asked here"_s) && !page.shows(u"comes by itself"_s));
        QCOMPARE(page.chosen(), QString());
        page.press(Qt::Key_Return);
        QVERIFY(!page.always.on());
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        QVERIFY(page.shows(u"no other is let in"_s));
        page.read();
        page.press(Qt::Key_Return);
        QTRY_VERIFY(page.is("loading"));
        // The child cannot take back what was allowed, to allow another one.
        for (const Qt::Key key : {Qt::Key_Down, Qt::Key_Return})
            page.press(key);
        QVERIFY(page.is("loading"));
        QCOMPARE(page.guests.allowed(), 1);
        page.press(Qt::Key_Escape);
        QTRY_VERIFY(!page.is("loading"));
        page.press(Qt::Key_Down);
        page.press(Qt::Key_Return);
        QCOMPARE(page.guests.allowed(), 1);
        QVERIFY(page.shows(u"allowed already"_s));
        QVERIFY(page.shows(u"comes by itself"_s) && !page.shows(u"is asked here"_s));
        // The time is over. Until the home screen closes the page, it is still not a grown-up's.
        page.lent = "";
        page.kids.ask([](bool) {});
        QTRY_VERIFY(!page.guests.lent());
        page.read();
        QVERIFY(!page.shows(ready));
        page.press(Qt::Key_Return);
        QVERIFY(!page.always.on());
        // Leaving it does not ask whether phones should always find this TV.
        page.press(Qt::Key_Escape);
        QVERIFY(!page.window->isVisible());
        QVERIFY(!page.always.on());
    }

    /// The question whether phones may always find the TV was up when a child got it, together with a phone
    /// that may show something. The service then says that no child is in the way, but it is one who presses.
    void aChildCameToTheQuestion()
    {
        Page page;
        opened(page);
        shown(page);
        page.press(Qt::Key_Escape);
        sees(page, offer, u"Yes, always"_s);
        page.read();
        page.who = "Mia";
        page.lent = "one";
        page.press(Qt::Key_Return);
        QTRY_COMPARE(page.kids.lent(), u"one"_s);
        answered(page);
        QVERIFY(!page.always.on());
    }

    /// What is allowed for good says so, and nobody is told to expect a question that does not come.
    void aChildsOwn()
    {
        Page page;
        page.who = "Mia";
        page.lent = "one";
        page.keeps = true;
        page.open();
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        QVERIFY(page.shows(u"also on other days"_s) && !page.shows(u"for four hours"_s));
        // Without a network there is nothing to say about what comes.
        page.press(Qt::Key_Escape);
        QTRY_VERIFY(page.shows(u"not on a network"_s));
        QVERIFY(!page.shows(u"is asked here"_s) && !page.shows(u"comes by itself"_s));

        Page other;
        other.door.useOnly(QHostAddress::LocalHost);
        other.door.setOpen(true);
        other.who = "Mia";
        other.lent = "one";
        other.only = true;
        other.open();
        QTRY_VERIFY(other.shows(u"joined the network anew"_s));
        QVERIFY(!other.shows(u"that you allow here"_s));
        QVERIFY(other.shows(u"comes by itself"_s) && !other.shows(u"is asked here"_s));
    }

    /// The last one here was a grown-up, and the service has not said yet who it is now.
    void nobodyKnowsWhoItIs()
    {
        Page page;
        page.door.useOnly(QHostAddress::LocalHost);
        page.door.setOpen(true);
        opened(page);
        QVERIFY(page.shows(ready));
        QVERIFY(!page.shows(u"a grown-up is asked here"_s) && !page.shows(u"comes by itself"_s));
        page.window->hide();
        page.answers = false;
        page.open();
        page.read();
        QVERIFY(!page.shows(ready));
        page.press(Qt::Key_Return);
        QVERIFY(!page.always.on());
        // It asks again by itself.
        page.answers = true;
        QTRY_VERIFY_WITH_TIMEOUT(page.shows(ready), 15000);
        // The first question gives up after eight seconds. That is no news by now.
        QSignalSpy emptied(&page.guests, &Guests::emptied);
        QTRY_VERIFY_WITH_TIMEOUT(page.kids.findChildren<QLocalSocket *>().isEmpty(), 15000);
        QVERIFY(page.shows(ready));
        QCOMPARE(emptied.size(), 0);
    }

    /// Two questions, and the answer to the first is read last: it says how things were.
    void anOlderAnswerIsNoNews()
    {
        QTemporaryDir folder;
        QLocalServer family;
        QVERIFY(family.listen(folder.filePath(u"family"_s)));
        Kids kids(folder.filePath(u"family"_s));
        QList<QLocalSocket *> lines;
        for (int i = 0; i < 2; i++) {
            kids.ask([](bool) {});
            QTRY_VERIFY(family.hasPendingConnections());
            lines << family.nextPendingConnection();
        }
        lines[1]->write("{\"who\": \"c1\", \"lent\": \"now\"}\n");
        QTRY_COMPARE(kids.lent(), u"now"_s);
        lines[0]->write("{\"who\": \"grown\"}\n");
        QTRY_VERIFY(kids.findChildren<QLocalSocket *>().isEmpty());
        QCOMPARE(kids.lent(), u"now"_s);
        QVERIFY(!kids.grown());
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

    /// A child took the TV while the second question was up, also together with a phone that may show
    /// something: that is no yes to the one before.
    void childAfterAllow_data()
    {
        QTest::addColumn<QByteArray>("lent");
        QTest::newRow("a child") << QByteArray();
        QTest::newRow("a child with a phone") << QByteArray("one");
    }
    void childAfterAllow()
    {
        QFETCH(QByteArray, lent);
        Page page;
        opened(page);
        page.ask();
        QTRY_VERIFY(page.is("asked"));
        page.read();
        page.press(Qt::Key_Return);
        page.read();
        page.who = "Mia";
        page.lent = lent;
        page.press(Qt::Key_Return);
        answered(page);
        QCOMPARE(page.guests.allowed(), 0);
        QVERIFY(!page.stage.busy());
        QVERIFY(!page.always.on());
        // Nor was it decided for the grown-ups.
        page.who = "grown";
        page.lent = "";
        answered(page);
        QVERIFY(page.always.open());
    }

    /// Someone closes the page, a phone comes in between, and the question has its answer by the way.
    void notTwice()
    {
        Page page;
        opened(page);
        shown(page);
        page.press(Qt::Key_Escape);
        sees(page, offer, u"Yes, always"_s);
        page.ask(u"192.0.2.9"_s);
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
        shown(page);
        page.press(Qt::Key_Escape);
        sees(page, offer, u"Yes, always"_s);
        page.ask(u"192.0.2.9"_s);
        QTRY_VERIFY(page.is("asked"));
        page.guests.withdraw(QHostAddress(u"192.0.2.9"_s));
        for (int i = 0; i < 2; ++i) {
            page.read();
            page.press(Qt::Key_Return);
        }
        QTRY_COMPARE(page.guests.allowed(), 2);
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
    /// What stands in for a name reads well at the beginning of a sentence only.
    void sentWithoutAName()
    {
        Page page;
        opened(page);
        page.ask(u"192.0.2.7"_s, u"A phone or computer"_s);
        QTRY_VERIFY(page.shows(u"A phone or computer wants to show"_s));
        page.guests.answer(true);
        QTRY_VERIFY(page.shows(u"Loading what was sent…"_s));
        QVERIFY(!page.shows(u"A phone"_s));
    }

    /// The colours are the home screen's (home/ui/Look.qml), and a new one there is missed here.
    void coloursOfTheHomeScreen()
    {
        QFile look(QStringLiteral(HERE "/../home/ui/Look.qml"));
        QVERIFY(look.open(QFile::ReadOnly));
        const QRegularExpression one(u"^        (\\w+): \\[\"(#\\w{6})\", \"#\\w{6}\"\\]"_s, QRegularExpression::MultilineOption);
        Page page;
        int found = 0;
        for (auto all = one.globalMatch(QString::fromUtf8(look.readAll())); all.hasNext(); ++found) {
            const auto colour = all.next();
            page.window->setProperty("colour", colour.captured(1));
            QCOMPARE(page.window->property("accent").value<QColor>().name(), colour.captured(2));
        }
        QVERIFY(found >= 6);
        page.window->setProperty("colour", QString());
        QCOMPARE(page.window->property("accent").value<QColor>().name(), u"#f0a070"_s);
    }

    /// The questions grow with the size chosen for the home screen, and still have room.
    void questionsFollowTheSize_data()
    {
        QTest::addColumn<bool>("child");
        QTest::newRow("grown-up") << false;
        QTest::newRow("child") << true;
    }
    void questionsFollowTheSize()
    {
        QFETCH(const bool, child);
        Page page;
        if (child) {
            page.who = "Mia";
            page.lent = "one";
            page.keeps = true;
            page.open();
            QTRY_VERIFY(page.shows(u"For a grown-up"_s));
        } else {
            opened(page);
        }
        const auto wide = [&page] { return page.window->property("u").toDouble(); };
        const double before = wide();
        page.window->setProperty("size", 1.6);
        QCOMPARE(wide(), before * 1.6);
        page.ask(u"192.0.2.7"_s, u"The old tablet from the kitchen"_s);
        QTRY_VERIFY(page.is("asked"));
        QCOMPARE(wide(), before * 1.4);
        QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Arabic, u"Noto Sans Arabic"_s); // As in main.cpp.
        Words words(QStringLiteral(HERE "/words"));
        const auto back = qScopeGuard([&words] { words.speak(u"en"_s); });
        QStringList files = QDir(QStringLiteral(HERE "/words")).entryList({u"*.json"_s});
        for (const QString &file : files << u"en.json"_s) {
            words.speak(file.chopped(5));
            page.engine.retranslate();
            QTRY_VERIFY(!page.window->grabWindow().isNull());
            double top = 9999, below = 0, right = 0;
            Page::look(page.window->contentItem(), [&](const QQuickItem *item) {
                if (item->property("text").toString().isEmpty())
                    return;
                top = std::min(top, item->mapToScene({0, 0}).y());
                below = std::max(below, item->mapToScene({0, item->height()}).y());
                right = std::max(right, item->mapToScene({item->width(), 0}).x());
            });
            if (qEnvironmentVariableIsSet("PICTURES"))
                page.window->grabWindow().save(qEnvironmentVariable("PICTURES") + (child ? u"/asks-child-"_s : u"/asks-"_s) + file.chopped(5) + u".png"_s);
            QVERIFY2(top > 20 && below + 20 < page.window->height() && right <= page.window->width(), qPrintable(u"%1: %2 to %3, %4 wide"_s.arg(file).arg(top).arg(below).arg(right)));
        }
    }

    /// With large words the ways do not fit on one screen. Down shows the rest, and only then a switch is chosen:
    /// OK must not turn one that is out of sight.
    void largeWordsMove()
    {
        Page page;
        opened(page);
        allowed(page);
        page.press(Qt::Key_Down);
        page.press(Qt::Key_Escape);
        sees(page, howTo, askAgain);
        page.press(Qt::Key_Up);
        const auto number = [&page](const char *what) { return page.window->property(what).toDouble(); };
        page.window->setProperty("size", 1.6);
        Words words(QStringLiteral(HERE "/words"));
        const auto back = qScopeGuard([&words] { words.speak(u"en"_s); });
        QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Arabic, u"Noto Sans Arabic"_s); // As in main.cpp.
        const QStringList files = QDir(QStringLiteral(HERE "/words")).entryList({u"*.json"_s});
        for (const QString &file : files + QStringList{u"en.json"_s}) {
            const auto picture = [&page, &file](const QString &which) {
                QTRY_VERIFY(!page.window->grabWindow().isNull()); // Things move with the next picture.
                if (qEnvironmentVariableIsSet("PICTURES"))
                    page.window->grabWindow().save(qEnvironmentVariable("PICTURES") + which + file.chopped(5) + u".png"_s);
            };
            words.speak(file.chopped(5));
            page.engine.retranslate();
            picture(u"/large-"_s);
            QVERIFY2(number("most") > 0 && number("moved") == 0 && page.chosen().isEmpty(), qPrintable(file));
            page.read();
            const bool on = page.always.on();
            page.press(Qt::Key_Return);
            answered(page);
            QCOMPARE(page.always.on(), on);
            int presses = 0;
            for (; number("moved") < number("most") && presses < 20; ++presses)
                page.press(Qt::Key_Down);
            QVERIFY2(presses < 9 && page.chosen() != QString() && number("row") == 0, qPrintable(u"%1: %2 presses"_s.arg(file).arg(presses)));
            picture(u"/large-end-"_s);
            // The switches are whole, and nothing of the ways is behind them.
            double below = 0, above = 9999, end = 0;
            Page::look(page.window->contentItem(), [&](const QQuickItem *item) {
                if (item->metaObject()->indexOfProperty("chosen") >= 0) {
                    above = std::min(above, item->mapToScene({0, 0}).y());
                    end = std::max(end, item->mapToScene({0, item->height()}).y());
                } else if (!item->property("text").toString().isEmpty() && item->parentItem()->metaObject()->indexOfProperty("chosen") < 0)
                    below = std::max(below, item->mapToScene({0, item->height()}).y());
            });
            QVERIFY2(below > 0 && below + 15 <= above && end <= page.window->height() - 60, qPrintable(u"%1: %2, %3 to %4"_s.arg(file).arg(below).arg(above).arg(end)));
            page.press(Qt::Key_Return);
            QTRY_COMPARE(page.always.on(), !on);
            for (int i = 0; i < 20 && number("moved") > 0; ++i)
                page.press(Qt::Key_Up);
            QCOMPARE(number("moved"), 0.0);
        }
        // Something came and was stopped while the last switch was chosen: that one is in sight afterwards.
        const auto allowedNow = page.guests.allowed();
        QVERIFY(allowedNow > 0);
        while (number("row") == 0)
            page.press(Qt::Key_Down);
        page.ask();
        QTRY_VERIFY(page.is("loading"));
        page.press(Qt::Key_Down);
        QCOMPARE(page.chosen(), askAgain);
        page.press(Qt::Key_Escape);
        QTRY_VERIFY(!page.is("loading"));
        page.read();
        QTRY_VERIFY(number("moved") > 0 && number("moved") == number("most"));
        QCOMPARE(page.chosen(), askAgain);
        // Moved away from it with a mouse, it is no longer chosen.
        const QPoint middle(page.window->width() / 2, page.window->height() / 2);
        QTest::wheelEvent(page.window, middle, {0, 1200});
        QTRY_COMPARE(number("moved"), 0.0);
        QVERIFY(page.chosen().isEmpty());
        page.press(Qt::Key_Return);
        QCOMPARE(page.guests.allowed(), allowedNow);
        page.press(Qt::Key_Down);
        QCOMPARE(number("row"), 0.0);
        while (number("moved") > 0)
            page.press(Qt::Key_Up);
        QTest::wheelEvent(page.window, middle, {0, -120});
        QTRY_VERIFY(number("moved") > 0 && number("moved") < number("most"));
        QTest::wheelEvent(page.window, middle, {0, 1200});
        QTRY_COMPARE(number("moved"), 0.0);
        QTest::mousePress(page.window, Qt::LeftButton, {}, middle);
        for (int y = 0; y <= 200; y += 20)
            QTest::mouseMove(page.window, middle - QPoint(0, y));
        QTest::mouseRelease(page.window, Qt::LeftButton, {}, middle - QPoint(0, 200));
        QTRY_VERIFY(number("moved") > 100);
        page.press(Qt::Key_Up);
        // With slightly larger ones the first switch is in sight at once, so OK may turn it.
        page.window->setProperty("size", 1.1);
        QTRY_VERIFY(!page.window->grabWindow().isNull());
        QVERIFY(number("most") > 0 && number("moved") == 0 && !page.chosen().isEmpty());
        // A click on one that is cut off shows it and turns it.
        page.read();
        const bool on = page.always.on();
        const QQuickItem *first = nullptr;
        Page::look(page.window->contentItem(), [&first](const QQuickItem *item) { if (!first && item->metaObject()->indexOfProperty("chosen") >= 0) first = item; });
        QVERIFY(first);
        QTest::mouseClick(page.window, Qt::LeftButton, {}, first->mapToScene({200, 20}).toPoint());
        QTRY_COMPARE(page.always.on(), !on);
        QCOMPARE(number("moved"), number("most"));
        while (number("moved") > 0)
            page.press(Qt::Key_Up);
        page.window->setProperty("size", 1.6);
        QTRY_VERIFY(!page.window->grabWindow().isNull());
        page.press(Qt::Key_Down);
        QVERIFY(number("moved") > 0);
        // Smaller again, and nothing is left out of sight.
        page.window->setProperty("size", 1.0);
        QTRY_COMPARE(number("moved"), 0.0);
        QVERIFY(!page.chosen().isEmpty());
    }

    /// Who wants to shut out a phone that sends again and again chooses that while something loads or after it, at
    /// every size, and whether its film played or not.
    void shutOutWithLargeWords_data()
    {
        QTest::addColumn<double>("size");
        QTest::addColumn<bool>("played");
        for (const double size : {1.0, 1.1, 1.25, 1.4, 1.6})
            for (const bool played : {false, true})
                QTest::addRow("%.2f %s", size, played ? "played" : "stopped") << size << played;
    }
    void shutOutWithLargeWords()
    {
        QFETCH(const double, size);
        QFETCH(const bool, played);
        Page page;
        opened(page);
        page.window->setProperty("size", size);
        allowed(page);
        page.press(Qt::Key_Down);
        QTRY_VERIFY(!page.window->grabWindow().isNull());
        for (int i = 0; i < 2; ++i) {
            if (played) {
                page.player.seen();
                QTRY_VERIFY(!page.is("loading"));
                QTRY_VERIFY(!page.window->grabWindow().isNull());
                page.stage.end();
            } else {
                page.press(Qt::Key_Escape);
            }
            QTRY_VERIFY(page.is("plain"));
            sees(page, howTo, askAgain);
            if (i == 0) {
                page.ask();
                QTRY_VERIFY(page.is("loading"));
                sees(page, loading, askAgain);
            }
        }
        page.press(Qt::Key_Return);
        QCOMPARE(page.guests.allowed(), 0);
    }

    /// Whoever cannot read grey on dark blue chose black and white for the home screen.
    void contrastOfTheHomeScreen()
    {
        Page page;
        opened(page);
        const auto colour = [&page](const char *what) { return page.window->property(what).value<QColor>().name(); };
        QVERIFY(colour("ground") == u"#0b0d12"_s && colour("dim") == u"#aab2c3"_s);
        page.window->setProperty("contrast", true);
        QVERIFY(colour("ground") == u"#000000"_s && colour("dim") == u"#ffffff"_s && colour("ink") == u"#ffffff"_s);
        if (qEnvironmentVariableIsSet("PICTURES"))
            page.window->grabWindow().save(qEnvironmentVariable("PICTURES") + u"/contrast.png"_s);
    }

    /// The ways and the switches below them share one screen, and what is too long runs into the other.
    void fitsInEveryLanguage_data()
    {
        QTest::addColumn<bool>("child");
        QTest::newRow("grown-up") << false;
        QTest::newRow("child") << true;
    }
    void fitsInEveryLanguage()
    {
        QFETCH(const bool, child);
        Page page;
        if (child) {
            page.who = "Mia";
            page.lent = "one";
            page.open();
            QTRY_VERIFY(page.shows(u"For a grown-up"_s));
        } else {
            opened(page);
            allowed(page);
            page.press(Qt::Key_Down);
            page.press(Qt::Key_Escape);
            sees(page, howTo, askAgain);
        }
        QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Arabic, u"Noto Sans Arabic"_s); // As in main.cpp.
        Words words(QStringLiteral(HERE "/words"));
        const auto back = qScopeGuard([&words] { words.speak(u"en"_s); });
        const QStringList files = QDir(QStringLiteral(HERE "/words")).entryList({u"*.json"_s});
        QVERIFY(files.size() >= 11);
        for (const QString &file : files) {
            words.speak(file.chopped(5));
            page.engine.retranslate();
            QVERIFY2(!page.shows(howTo), qPrintable(file));
            double below = 0, above = page.window->height() - 60;
            QTRY_VERIFY(!page.window->grabWindow().isNull()); // Things move with the next picture.
            Page::look(page.window->contentItem(), [&](const QQuickItem *item) {
                if (item->metaObject()->indexOfProperty("chosen") >= 0)
                    above = std::min(above, item->mapToScene({0, 0}).y());
                else if (!item->property("text").toString().isEmpty() && item->parentItem()->metaObject()->indexOfProperty("chosen") < 0)
                    below = std::max(below, item->mapToScene({0, item->height()}).y());
            });
            // There Qt draws a line of a fixed height over the next one, which no size tells.
            const QRegularExpression runsIn(u"[A-Za-z0-9][،؛؟]"_s);
            for (const QString &text : page.texts())
                QVERIFY2(!text.contains(runsIn), qPrintable(text));
            // To look at them: PICTURES=/some/folder
            if (qEnvironmentVariableIsSet("PICTURES"))
                page.window->grabWindow().save(qEnvironmentVariable("PICTURES") + (child ? u"/child-"_s : u"/"_s) + file.chopped(5) + u".png"_s);
            QCOMPARE(page.window->property("most").toDouble(), 0.0); // At this size nobody has to move it.
            QVERIFY2(below > 500 && below + 15 <= above, qPrintable(u"%1: the ways end at %2, the switches begin at %3"_s.arg(file).arg(below).arg(above)));
        }
    }
};
QTEST_MAIN(Pages)
#include "page.moc"
