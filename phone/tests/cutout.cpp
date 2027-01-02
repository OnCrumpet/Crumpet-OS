#include "../src/cutout.h"
#include <QDir>
#include <QTemporaryDir>
#include <QTest>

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
