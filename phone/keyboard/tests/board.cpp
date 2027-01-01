#include "board.h"
#include <QFile>
#include <QTest>

using namespace Qt::StringLiterals;

static QString contents(const QString &name)
{
    QFile file(QStringLiteral(LAYOUTS "/") + name + u".keys"_s);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

/// A keyboard with somebody at it, whose clock goes on with what they do.
struct Typist {
    Board board;
    qint64 now = 1000;
    QString text, rest;    // what an application would have before and after its cursor
    bool answers = true;   // it says what is around its cursor
    QList<Act> acts;

    explicit Typist(const QStringList &languages = {u"en"_s}, double width = 360)
    {
        QList<Layout> layouts;
        for (const QString &name : languages)
            layouts << Layout::read(name, contents(name));
        board.setLayouts(layouts, Layout::read(u"signs"_s, contents(u"signs"_s)));
        board.setSize(width, qMin(width - 6, 640.0), 62, 55);
        board.begin({});
    }
    QPointF where(const QString &name) const
    {
        for (const Key &key : board.keys())
            if (key.kind == Key::Letter ? key.lower == name : (name == u" " ? key.kind == Key::Space : name == words[key.kind]))
                return key.place.center();
        qFatal("no such key: %s", qPrintable(name));
    }
    void take()
    {
        const auto fresh = board.take();
        for (const Act &act : fresh) {
            if (act.what == Act::Delete || act.what == Act::Swap)
                text.chop(1);
            if (act.what == Act::Enter)
                text += u'\n';
            text += act.text;
            if (act.what == Act::Left) {
                rest.prepend(text.right(1));
                text.chop(1);
            } else if (act.what == Act::Right) {
                text += rest.left(1);
                rest.remove(0, 1);
            }
        }
        acts << fresh;
        if (answers && !fresh.isEmpty())
            board.setAround(text, rest, now);
    }
    void wait(int ms)
    {
        for (const qint64 end = now + ms; now < end;) {
            now += 15;
            board.tick(now);
            take();
        }
    }
    void down(const QString &key, int finger = 0) { board.down(finger, where(key), now); take(); }
    void move(const QString &key, double dx, int finger = 0) { board.move(finger, where(key) + QPointF(dx, 0), now); take(); }
    void up(int finger = 0) { board.up(finger, now); take(); }
    void tap(const QString &key, int ms = 45) { down(key); wait(ms); up(); wait(45); }
    void type(const QString &all) { for (const QChar c : all) tap(QString(c)); }
    static inline const QStringList words = {u""_s, u"space"_s, u"shift"_s, u"delete"_s, u"enter"_s, u"page"_s, u"globe"_s, u"hide"_s, u"emoji"_s, u"group"_s, u"gap"_s};
};

class Tests : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void layoutsAreWhole()
    {
        for (const QString &name : {u"ar"_s, u"de"_s, u"en"_s, u"es"_s, u"fr"_s, u"it"_s, u"pt"_s, u"ru"_s, u"signs"_s}) {
            QString wrong;
            const Layout layout = Layout::read(name, contents(name), &wrong);
            QVERIFY2(!layout.isEmpty(), qPrintable(wrong));
            const Layout shared = Layout::read(u"signs"_s, contents(u"signs"_s));
            for (auto page = layout.pages.begin(); page != layout.pages.end(); ++page) {
                QCOMPARE(page->size(), 4); // or the app would change its size with the page
                bool leaves = false;
                for (const auto &row : *page)
                    for (const Key &key : row) {
                        leaves |= key.kind == Key::Hide;
                        QVERIFY(key.kind != Key::Page || layout.pages.contains(key.page) || shared.pages.contains(key.page) || key.page == u"letters");
                    }
                QVERIFY(leaves);
            }
        }
    }
    void readsLayout()
    {
        QString wrong;
        const Layout layout = Layout::read(u"x"_s, u"// hello\nname Ex\n[letters]\na ß shift*1.5 * page:signs:12:3*2\n[more]\na b c"_s, &wrong);
        const auto row = layout.pages[u"letters"_s][0];
        QCOMPARE(layout.name, u"Ex"_s);
        QCOMPARE(layout.brief, u"X"_s);
        QCOMPARE(row[0].upper, u"A"_s);
        QCOMPARE(row[1].upper, u"ß"_s);
        QCOMPARE(row[2].kind, Key::Shift);
        QCOMPARE(row[2].wide, 1.5);
        QCOMPARE(row[3].lower, u"*"_s);
        QCOMPARE(row[4].page, u"signs"_s);
        QCOMPARE(row[4].lower, u"12:3"_s);
        QCOMPARE(layout.more[u"a"_s], (QStringList{u"b"_s, u"c"_s}));
        QVERIFY(Layout::read(u"x"_s, u"a b c"_s, &wrong).isEmpty());
        QVERIFY(wrong.contains(u"line 1"_s));
        QVERIFY(Layout::read(u"x"_s, u"name X"_s, &wrong).isEmpty());
    }
    void nothingBetweenKeys()
    {
        const Typist one;
        const auto &keys = one.board.keys();
        for (double y = 62; y < 62 + 4 * 55; y += 3)
            for (double x = 0; x <= 360; x += 3)
                QVERIFY(keyAt(keys, {x, y}) >= 0);
        QCOMPARE(keyAt(keys, {100, 50}), -1);
        QCOMPARE(keyAt(keys, {1, 62 + 60}), 10); // left of "a", where the row is shorter
        for (const Key &key : keys)
            QVERIFY(key.place.height() >= 44 && key.place.width() >= 34);
    }
    void sentences()
    {
        Typist one;
        one.type(u"hello  how are you? well. i.e"_s.replace(u'?', u'.'));
        QCOMPARE(one.text, u"Hello. How are you. Well. I.e"_s);
        one.tap(u"enter"_s);
        one.type(u"a"_s);
        QCOMPARE(one.text.right(2), u"\nA"_s);
    }
    void sentencesWithoutAnswers()
    {
        Typist one;
        one.answers = false;
        one.type(u"ab. c  d"_s);
        QCOMPARE(one.text, u"Ab. C  d"_s); // two spaces stay: nothing says that the last is still there
    }
    void slowSpacesStay()
    {
        Typist one;
        one.type(u"a "_s);
        one.wait(800);
        one.type(u" b"_s);
        QCOMPARE(one.text, u"A  b"_s);
    }
    void noCapitals_data()
    {
        QTest::addColumn<uint>("hint");
        QTest::addColumn<uint>("purpose");
        QTest::addColumn<QString>("typed");
        QTest::newRow("nothing said") << 0u << 0u << u"A. B"_s;
        QTest::newRow("Qt") << 7u << 0u << u"A. B"_s;
        QTest::newRow("Qt, none wanted") << 3u << 0u << u"a. b"_s;
        QTest::newRow("GTK") << 1u << 0u << u"A. B"_s;
        QTest::newRow("password") << 0u << 8u << u"a. b"_s;
        QTest::newRow("hidden") << 0x40u << 0u << u"a. b"_s;
        QTest::newRow("secret") << 0x87u << 0u << u"a. b"_s;
        QTest::newRow("email") << 7u << 6u << u"a. b"_s;
        QTest::newRow("address") << 0u << 5u << u"a. b"_s;
        QTest::newRow("terminal") << 0u << 12u << u"a. b"_s;
        QTest::newRow("all") << 0x10u << 0u << u"A. B"_s;
    }
    void noCapitals()
    {
        QFETCH(uint, hint);
        QFETCH(uint, purpose);
        Typist one;
        one.board.begin(Wants::from(hint, purpose));
        one.type(u"a. b"_s);
        QTEST(one.text, "typed");
    }
    void names()
    {
        Typist one;
        one.board.begin(Wants::from(0, 7));
        one.type(u"ann o'neil"_s.remove(u'\''));
        QCOMPARE(one.text, u"Ann Oneil"_s);
    }
    void passwordsAreNotTouched()
    {
        Typist one;
        one.board.begin(Wants::from(0x80, 0));
        one.type(u"ab  c"_s);
        QCOMPARE(one.text, u"ab  c"_s);
        one.down(u"d"_s);
        QCOMPARE(one.board.bubble(), -1);
    }
    void shift()
    {
        Typist one;
        one.type(u"a"_s);
        one.tap(u"shift"_s);
        QCOMPARE(one.board.shift(), Board::Once);
        one.type(u"bc"_s);
        one.wait(500);
        one.tap(u"shift"_s);
        one.tap(u"shift"_s);
        QCOMPARE(one.board.shift(), Board::Locked);
        one.type(u"de f"_s);
        one.tap(u"shift"_s);
        one.type(u"g"_s);
        QCOMPARE(one.text, u"ABcDE Fg"_s);
    }
    void shiftOffAtTheStart()
    {
        Typist one;
        QCOMPARE(one.board.shift(), Board::Auto);
        one.tap(u"shift"_s);
        one.wait(300);
        QCOMPARE(one.board.shift(), Board::Off);
        one.type(u"a"_s);
        QCOMPARE(one.text, u"a"_s);
    }
    void shiftHeld()
    {
        Typist one;
        one.type(u"a"_s);
        one.down(u"shift"_s, 1);
        one.type(u"bc"_s);
        one.up(1);
        one.type(u"d"_s);
        QCOMPARE(one.text, u"ABCd"_s);
    }
    void fingersOverlap()
    {
        Typist one;
        // Each finger comes down before the one before it is up.
        int i = 0;
        for (const QChar c : u"quick brown fox"_s) {
            one.down(QString(c), i % 5);
            one.wait(30);
            if (i > 0)
                one.up((i - 1) % 5);
            one.wait(30);
            ++i;
        }
        one.up((i - 1) % 5);
        QCOMPARE(one.text, u"Quick brown fox"_s);
    }
    void lateAnswer()
    {
        // The application still says "a." when the space after it was typed as well.
        Typist one;
        one.answers = false;
        one.board.setAround(u"x"_s, {}, one.now);
        one.type(u"a. "_s);
        one.board.setAround(u"xa."_s, {}, one.now);
        one.type(u"b"_s);
        QCOMPARE(one.text, u"a. B"_s);
    }
    void sameAnswer()
    {
        Typist one;
        one.type(u"a"_s);
        one.wait(200);
        one.tap(u"enter"_s);
        one.board.setAround(u"A"_s, {}, one.now); // GTK after a key
        one.board.setAround(u"A"_s, {}, one.now + 200);
        one.answers = false;
        one.type(u"b"_s);
        QCOMPARE(one.text, u"A\nB"_s);
    }
    void accents()
    {
        Typist one;
        one.type(u"x"_s);
        one.down(u"e"_s);
        one.wait(400);
        QCOMPARE(one.board.choices().texts.first(), u"é"_s);
        one.up();
        one.down(u"e"_s);
        one.wait(400);
        one.move(u"e"_s, 85);
        one.up();
        QCOMPARE(one.text, u"Xéè"_s);
        one.tap(u"shift"_s);
        one.tap(u"a"_s, 400);
        QCOMPARE(one.text, u"XéèÀ"_s);
        one.down(u"o"_s); // on the right they go to the left
        one.wait(400);
        QCOMPARE(one.board.choices().texts.last(), u"9"_s);
        QVERIFY(one.board.choices().place.right() <= 360 && one.board.choices().place.left() >= 0);
        one.move(u"o"_s, -45);
        one.up();
        QCOMPARE(one.text, u"XéèÀô"_s);
    }
    void deleteRepeats()
    {
        Typist one;
        one.tap(u"delete"_s);
        QCOMPARE(one.acts.size(), 1);
        one.down(u"delete"_s);
        one.wait(390);
        QCOMPARE(one.acts.size(), 2);
        one.wait(1000);
        const auto first = one.acts.size();
        QVERIFY(first > 12 && first < 30);
        one.wait(1000);
        QVERIFY(one.acts.size() - first > first); // faster by now
        one.up();
        const auto end = one.acts.size();
        one.wait(300);
        QCOMPARE(one.acts.size(), end);
    }
    void spaceMovesTheCursor()
    {
        Typist one;
        one.type(u"abc"_s);
        one.wait(200);
        one.acts.clear();
        one.down(u" "_s);
        for (int dx = 0; dx >= -120; dx -= 5) {
            one.move(u" "_s, dx);
            one.wait(15);
        }
        QCOMPARE(one.acts, QList<Act>(3, Act{Act::Left})); // no further than the beginning
        one.move(u" "_s, -100);
        one.up();
        QCOMPARE(one.text, u"A"_s);
        one.tap(u" "_s, 500); // held and not moved: nothing
        QCOMPARE(one.text + one.rest, u"Abc"_s);
    }
    void slidingOff()
    {
        Typist one;
        one.type(u"x"_s);
        one.down(u"a"_s);
        one.move(u"a"_s, 36);
        one.up();
        QCOMPARE(one.text, u"Xs"_s); // onto the next letter
        one.down(u"enter"_s);
        one.move(u"enter"_s, -90);
        one.up();
        QCOMPARE(one.text, u"Xs"_s);
        one.down(u"a"_s);
        one.board.cancel();
        one.up();
        QCOMPARE(one.text, u"Xs"_s);
    }
    void pages()
    {
        Typist one;
        one.type(u"a"_s);
        one.tap(u"page"_s);
        QCOMPARE(one.board.page(), u"signs"_s);
        one.type(u"12 "_s);
        QCOMPARE(one.board.page(), u"letters"_s);
        QCOMPARE(one.text, u"A12 "_s);
        one.tap(u"page"_s);
        one.tap(u"page"_s); // the first of two
        QCOMPARE(one.board.page(), u"signs2"_s);
    }
    void languages()
    {
        Typist one({u"en"_s, u"fr"_s});
        one.type(u"q"_s);
        one.tap(u"globe"_s);
        QCOMPARE(one.board.language(), u"fr"_s);
        QCOMPARE(one.board.keys().first().lower, u"a"_s);
        one.board.begin({});
        QCOMPARE(one.board.language(), u"fr"_s);
        one.tap(u"globe"_s);
        QCOMPARE(one.board.language(), u"en"_s);
        const Typist alone;
        for (const Key &key : alone.board.keys())
            QVERIFY(key.kind != Key::Globe);
    }
    void fields()
    {
        Typist one;
        one.board.begin(Wants::from(0, 2));
        QCOMPARE(one.board.page(), u"digits"_s);
        one.type(u"42"_s);
        QCOMPARE(one.text, u"42"_s);
        one.board.begin(Wants::from(0x80, 2)); // a PIN
        QCOMPARE(one.board.page(), u"digits"_s);
        QVERIFY(one.board.wants().secret);
        one.board.begin(Wants::from(0, 4));
        QCOMPARE(one.board.page(), u"phone"_s);
        one.board.begin(Wants::from(0, 6));
        one.type(u"a@"_s);
        QCOMPARE(one.text.right(2), u"a@"_s);
        one.board.begin(Wants::from(0, 5));
        one.type(u"/"_s);
        one.tap(u"."_s, 400);
        QCOMPARE(one.text.right(5), u"/.com"_s);
        one.board.setWants(Wants::from(0, 0));
        one.type(u","_s);
        one.tap(u"hide"_s);
        QCOMPARE(one.acts.last(), Act{Act::Hide});
    }
    // In the form of Unicode's list, which the real one is read from as well, below.
    static Emoji few()
    {
        QString list = u"# group: Smileys & Emotion\n"_s;
        for (int i = 0; i < 40; ++i)
            list += QString::number(0x1F600 + i, 16) + u" ; fully-qualified # x E1.0 face\n"_s;
        list += u"263A ; unqualified # x\n# group: People & Body\n1F44B ; fully-qualified # x E0.6 waving hand\n"_s;
        for (int tone = 0x1F3FB; tone <= 0x1F3FF; ++tone)
            list += u"1F44B "_s + QString::number(tone, 16) + u" ; fully-qualified # x\n"_s;
        list += u"1F9D1 1F3FB 200D 1F91D 200D 1F9D1 1F3FC ; fully-qualified # two people\n"_s;
        list += u"# group: Component\n1F3FB ; fully-qualified # x\n# group: Flags\n1F1E8 1F1E6 ; fully-qualified # x\n"_s;
        return Emoji::read(list);
    }
    void readsEmoji()
    {
        const Emoji emoji = few();
        QCOMPARE(emoji.groups.size(), 2);
        QCOMPARE(emoji.groups[0].all.size(), 41);
        QCOMPARE(emoji.groups[0].all.last(), u"👋"_s);
        QCOMPARE(emoji.groups[1].all, QStringList{u"🇨🇦"_s});
        QCOMPARE(emoji.tones.size(), 1);
        QCOMPARE(emoji.tones[u"👋"_s].size(), 6);
        QCOMPARE(emoji.tones[u"👋"_s].first(), u"👋"_s);
        QVERIFY(Emoji::read(u"<html>"_s).isEmpty());

        QFile file(u"/usr/share/unicode/emoji/emoji-test.txt"_s);
        if (!file.open(QIODevice::ReadOnly))
            QSKIP("Unicode's list is not here");
        const Emoji all = Emoji::read(QString::fromUtf8(file.readAll()));
        QCOMPARE(all.groups.size(), 8);
        for (const auto &group : all.groups)
            QVERIFY2(group.all.size() > 50, qPrintable(group.sign));
        for (const QStringList &tones : all.tones)
            QCOMPARE(tones.size(), 6);
    }
    void swipe(Typist &one, double dx)
    {
        const QPointF at = one.where(one.board.keys().first().lower) + QPointF(100, 0);
        one.board.down(0, at, one.now);
        for (int i = 1; i <= 10; ++i)
            one.board.move(0, at + QPointF(dx * i / 10, 0), one.now);
        one.up();
    }
    void emoji()
    {
        Typist one;
        const double height = one.board.height();
        for (const Key &key : one.board.keys())
            QVERIFY(key.kind != Key::Emoji); // without a list there is no key
        one.board.setEmoji(few(), {});
        one.tap(u"emoji"_s);
        QCOMPARE(one.board.page(), u"emoji"_s);
        QCOMPARE(one.board.height(), height);
        QCOMPARE(one.board.leaf().of, 2);
        QCOMPARE(one.board.group(), u"1"_s); // none used yet, so the faces
        one.tap(u"😀"_s);
        one.tap(u"😃"_s);
        QCOMPARE(one.text, u"😀😃"_s);
        QCOMPARE(one.board.page(), u"emoji"_s);
        QCOMPARE(one.board.recentEmoji(), (QStringList{u"😃"_s, u"😀"_s}));

        swipe(one, -80);
        QCOMPARE(one.board.leaf().at, 1);
        QCOMPARE(one.text, u"😀😃"_s); // a swipe types nothing
        one.down(u"👋"_s);
        one.wait(400);
        QCOMPARE(one.board.choices().texts.size(), 6);
        one.move(u"👋"_s, one.board.choices().chosen == 0 ? 40 : -40);
        one.up();
        QCOMPARE(one.text, u"😀😃👋🏻"_s);
        swipe(one, -80);
        QCOMPARE(one.board.group(), u"2"_s);
        swipe(one, -80); // the end
        QCOMPARE(one.board.group(), u"2"_s);
        swipe(one, 80);
        QCOMPARE(one.board.group(), u"1"_s);
        QCOMPARE(one.board.leaf().at, 1);

        one.tap(u"page"_s);
        QCOMPARE(one.board.page(), u"letters"_s);
        one.tap(u"emoji"_s);
        QCOMPARE(one.board.group(), u"0"_s); // those used last
        QCOMPARE(one.board.keys().first().lower, u"👋🏻"_s);
        one.tap(u"😀"_s);
        QCOMPARE(one.board.keys().first().lower, u"👋🏻"_s); // nothing moves under the finger
        QCOMPARE(one.board.recentEmoji().first(), u"😀"_s);
    }
    void emojiOnItsSide()
    {
        Typist one;
        one.board.setEmoji(few(), {});
        one.tap(u"emoji"_s);
        swipe(one, -80);
        QCOMPARE(one.board.leaf().at, 1);
        one.board.setSize(800, 640, 62, 44);
        QCOMPARE(one.board.leaf().of, 1);
        QCOMPARE(one.board.leaf().at, 0);
        // An empty place is pressed, and no key.
        one.board.setSize(360, 354, 62, 55);
        swipe(one, -80);
        one.board.down(0, one.board.keys()[31].place.center(), one.now);
        QCOMPARE(one.board.pressed(), QList<int>());
        one.up();
    }
    void emojiOfAnOwnLayout()
    {
        Typist one;
        const Layout own = Layout::read(u"own"_s, u"[letters]\na b\nc d\ne f\ng h\npage:emoji:x space"_s);
        one.board.setLayouts({own}, {});
        one.board.setEmoji(few(), {QString()});
        QVERIFY(one.board.recentEmoji().isEmpty());
        const double height = one.board.height();
        one.tap(u"page"_s);
        QCOMPARE(one.board.page(), u"emoji"_s);
        QCOMPARE(one.board.height(), height);
        one.board.begin(Wants::from(0, 8)); // a password
        one.tap(u"page"_s);
        QCOMPARE(one.board.page(), u"letters"_s);
    }
    void emojiOnlyWhereTheyBelong()
    {
        Typist one;
        one.board.setEmoji(few(), {u"😀"_s});
        const auto there = [&] { return std::any_of(one.board.keys().begin(), one.board.keys().end(), [](const Key &key) { return key.kind == Key::Emoji; }); };
        QVERIFY(there());
        for (const uint purpose : {5u, 6u, 8u, 12u}) { // address, email, password, terminal
            one.board.begin(Wants::from(0, purpose));
            QVERIFY2(!there(), qPrintable(QString::number(purpose)));
        }
        one.board.begin(Wants::from(0x80, 0)); // sensitive
        QVERIFY(one.board.wants().secret == !there());
        one.board.begin(Wants::from(0, 7)); // a name
        QVERIFY(there());
        one.board.begin(Wants::from(0x80, 7));
        QVERIFY(!there());
        one.board.begin(Wants::from(0, 7));
        one.tap(u"emoji"_s);
        one.board.setWants(Wants::from(0x80, 7));
        QVERIFY(one.board.page() != u"emoji"_s);
        one.board.begin({});
        one.tap(u"emoji"_s);
        one.board.setWants(Wants::from(0xc0, 0)); // the field turns into a secret one
        QVERIFY(one.board.page() != u"emoji"_s);
    }
};

QTEST_GUILESS_MAIN(Tests)
#include "board.moc"
