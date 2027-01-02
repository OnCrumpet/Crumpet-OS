#include "../src/cutout.h"
#include <QDir>
#include <QScreen>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <sys/stat.h>

// A made-up phone: 1080 x 2340 pixels, seen as 360 x 780, with a round hole in the middle of the upper edge.
static const QByteArray hole = R"({"name": "Made up", "x-res": 1080, "y-res": 2340,
    "cutouts": [{"name": "front-camera", "path": "M 501 75 a 39 39 0 1 0 78 0 a 39 39 0 1 0 -78 0 Z"}]})";

class CutoutTest : public QObject
{
    Q_OBJECT
    static QString write(const QDir &folder, const QString &name, const QByteArray &what)
    {
        QFile file(folder.filePath(name));
        if (!file.open(QIODevice::WriteOnly) || file.write(what) != what.size())
            qFatal("cannot write");
        return file.fileName();
    }
    static bool near(const QRectF &a, const QRectF &b)
    {
        return std::abs(a.x() - b.x()) < 0.5 && std::abs(a.y() - b.y()) < 0.5 && std::abs(a.width() - b.width()) < 0.5 && std::abs(a.height() - b.height()) < 0.5;
    }
private Q_SLOTS:
    void theOutlineIsMeasured()
    {
        const auto panel = Cutout::read(hole);
        QCOMPARE(panel.size, QSize(1080, 2340));
        QCOMPARE(panel.holes.size(), 1);
        QVERIFY(near(panel.holes[0], {501, 36, 78, 78}));
    }
    void itGoesAlongWhenTheScreenTurns()
    {
        const auto panel = Cutout::read(hole);
        QVERIFY(near(Cutout::on(panel, {360, 780}, 0)[0], {167, 12, 26, 26}));
        QVERIFY(near(Cutout::on(panel, {780, 360}, 1)[0], {742, 167, 26, 26}));
        QVERIFY(near(Cutout::on(panel, {360, 780}, 2)[0], {167, 742, 26, 26}));
        QVERIFY(near(Cutout::on(panel, {780, 360}, 3)[0], {12, 167, 26, 26}));
        // Not in the middle, where a wrong direction would show.
        const Cutout::Panel aside{{360, 780}, {{20, 10, 30, 30}}};
        QVERIFY(near(Cutout::on(aside, {780, 360}, 1)[0], {740, 20, 30, 30}));
        QVERIFY(near(Cutout::on(aside, {780, 360}, 3)[0], {10, 310, 30, 30}));
    }
    void theEdgesKnowHowFarItReaches()
    {
        QTemporaryDir folder;
        Cutout cutout(write(folder.path(), "screen.json", hole));
        cutout.set({360, 780}, 0);
        QCOMPARE(qRound(cutout.top()), 38);
        QCOMPARE(cutout.left() + cutout.right(), 0);
        QCOMPARE(cutout.holes().size(), 1);
        QCOMPARE(cutout.bar(1), 42);
        cutout.set({780, 360}, 1);
        QCOMPARE(cutout.top() + cutout.left(), 0);
        QCOMPARE(qRound(cutout.right()), 38);
        QCOMPARE(cutout.bar(1), 30);
        cutout.set({780, 360}, 3);
        QCOMPARE(qRound(cutout.left()), 38);
        cutout.set({360, 780}, 2);
        QCOMPARE(cutout.top() + cutout.left() + cutout.right(), 0);
        // A monitor is not the phone's own screen.
        cutout.set({1920, 1080}, 0);
        QCOMPARE(cutout.top() + cutout.left() + cutout.right(), 0);
    }
    void oneInTheCornerBelongsToTheBar()
    {
        QTemporaryDir folder;
        Cutout cutout(write(folder.path(), "screen.json", R"({"x-res": 360, "y-res": 780, "cutouts": [{"path": "M 8 12 h 28 v 28 h -28 Z"}]})"));
        cutout.set({360, 780}, 0);
        QCOMPARE(cutout.top(), 40);
        QCOMPARE(cutout.left(), 0);
        // On its side the corner is the lower one once, next to the strip.
        cutout.set({780, 360}, 3);
        QCOMPARE(cutout.left(), 40);
        QCOMPARE(cutout.top() + cutout.right(), 0);
        cutout.set({780, 360}, 1);
        QCOMPARE(cutout.right(), 40);
        QCOMPARE(cutout.top() + cutout.left(), 0);
        cutout.set({360, 780}, 2);
        QCOMPARE(cutout.top() + cutout.left() + cutout.right(), 0);
    }
    void oneAsFarFromBothEdgesToo()
    {
        QTemporaryDir folder;
        for (const int x : {20, 320}) {
            Cutout cutout(write(folder.path(), "screen.json", QStringLiteral(R"({"x-res": 360, "y-res": 780, "cutouts": [{"path": "M %1 20 h 20 v 20 h -20 Z"}]})").arg(x).toUtf8()));
            cutout.set({360, 780}, 0);
            QCOMPARE(QList<qreal>({cutout.top(), cutout.left(), cutout.right()}), QList<qreal>({40, 0, 0}));
            cutout.set({780, 360}, 1);
            QCOMPARE(QList<qreal>({cutout.top(), cutout.left(), cutout.right()}), QList<qreal>({0, 0, 40}));
            cutout.set({780, 360}, 3);
            QCOMPARE(QList<qreal>({cutout.top(), cutout.left(), cutout.right()}), QList<qreal>({0, 40, 0}));
            cutout.set({360, 780}, 2);
            QCOMPARE(QList<qreal>({cutout.top(), cutout.left(), cutout.right()}), QList<qreal>({0, 0, 0}));
        }
    }
    void itTellsWhenThePhoneIsTurned()
    {
        // The new size comes first. Until it is known which way round, the hole is nowhere.
        QTemporaryDir folder;
        Cutout cutout(write(folder.path(), "screen.json", hole));
        cutout.set({360, 780}, 0);
        QSignalSpy told(&cutout, &Cutout::changed);
        cutout.set({780, 360}, 0);
        QCOMPARE(cutout.top() + cutout.right(), 0);
        cutout.setTurned(1);
        QCOMPARE(qRound(cutout.right()), 38);
        QCOMPARE(told.size(), 2);
        cutout.setTurned(1);
        QCOMPARE(told.size(), 2);
    }
    void itFollowsTheScreen()
    {
        QScreen *screen = QGuiApplication::primaryScreen();
        const QSize size = screen->size();
        QTemporaryDir folder;
        const auto across = [&](QSize s) { return QStringLiteral(R"({"x-res": %1, "y-res": %2, "cutouts": [{"path": "M %3 0 h 20 v 30 h -20 Z"}]})").arg(s.width()).arg(s.height()).arg(s.width() / 2).toUtf8(); };
        Cutout now(write(folder.path(), "now.json", across(size)));
        now.follow(screen);
        QCOMPARE(now.top(), 30);
        Cutout later(write(folder.path(), "later.json", across({400, 900})));
        later.follow(screen);
        QCOMPARE(later.top(), 0);
        Q_EMIT screen->geometryChanged(QRect(0, 0, 400, 900));
        QCOMPARE(later.top(), 30);
    }
    void whatIsNoFileIsNotWaitedFor()
    {
        // The page for emergency calls reads it too.
        QTemporaryDir folder;
        const QString pipe = folder.filePath("pipe");
        QCOMPARE(mkfifo(QFile::encodeName(pipe).constData(), 0600), 0);
        QTest::ignoreMessage(QtWarningMsg, qPrintable(pipe + " does not describe a screen"));
        Cutout none(pipe);
        QCOMPARE(none.bar(1), 30);
        const QString large = write(folder.path(), "large.json", hole + QByteArray(70000, ' '));
        QTest::ignoreMessage(QtWarningMsg, qPrintable(large + " does not describe a screen"));
        Cutout none2(large);
        none2.set({360, 780}, 0);
        QCOMPARE(none2.bar(1), 30);
    }
    void aWrongFileTakesNothingAway()
    {
        for (const QByteArray &wrong : {QByteArray(), QByteArray("[]"), QByteArray(R"({"x-res": 0, "y-res": 0, "cutouts": []})"),
                 QByteArray(R"({"x-res": 360, "y-res": 780, "cutouts": [{"path": "nothing"}]})"),
                 QByteArray(R"({"x-res": 360, "y-res": 780, "cutouts": [{"path": "M 0 0 h 360 v 700 h -360 Z"}]})")})
            QVERIFY2(Cutout::read(wrong).holes.isEmpty(), wrong);
    }
    void thePhoneIsFoundByItsName()
    {
        QTemporaryDir folder;
        const QDir all(folder.path());
        QVERIFY(all.mkdir("screens"));
        const QString names = write(all, "compatible", QByteArray("maker,phone-r2\0maker,phone\0maker,chip\0", 38)), none = all.filePath("none"), screens = all.filePath("screens");
        QCOMPARE(Cutout::file(none, screens, names), QString());
        const QString ours = write(screens, "maker,phone.json", hole);
        write(screens, "maker,chip.json", hole);
        QCOMPARE(Cutout::file(none, screens, names), ours);
        QCOMPARE(Cutout::file(ours, screens, none), ours);
        QCOMPARE(Cutout::file(none, screens, none), QString());
    }
};
QTEST_MAIN(CutoutTest)
#include "cutout.moc"
