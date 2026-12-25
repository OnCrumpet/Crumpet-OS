#include "../src/read.h"
#include <QBuffer>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTest>
#include <QtEndian>
using namespace reading;

class ReadTest : public QObject
{
    Q_OBJECT
    static QByteArray n(quint32 number, int bytes, bool little)
    {
        QByteArray out(bytes, 0);
        for (int i = 0; i < bytes; ++i)
            out[little ? i : bytes - 1 - i] = char(number >> (8 * i));
        return out;
    }
    /// What a camera writes: a first list with the date of the last change, and the date it was
    /// taken in a second list that the first one leads to.
    static QByteArray exif(bool little, const char *changed, const char *taken)
    {
        const auto entry = [&](int tag, int type, quint32 count, quint32 value) { return n(tag, 2, little) + n(type, 2, little) + n(count, 4, little) + n(value, 4, little); };
        QByteArray tiff = (little ? "II" : "MM") + n(42, 2, little) + n(8, 4, little);
        tiff += n(2, 2, little) + entry(0x0132, 2, 20, 56) + entry(0x8769, 4, 1, 38) + n(0, 4, little);
        tiff += n(1, 2, little) + entry(0x9003, 2, 20, 76) + n(0, 4, little);
        tiff += QByteArray(changed).leftJustified(20, 0) + QByteArray(taken).leftJustified(20, 0);
        return QByteArray("\xff\xd8\xff\xe1 some bytes Exif\0\0", 22) + tiff;
    }
    static QByteArray box(const char *name, const QByteArray &inside) { return n(inside.size() + 8, 4, false) + name + inside; }
    static Item item(const char *folder, const char *name, qint64 date = 0, qint64 size = 1000)
    {
        const QString in = QString::fromUtf8(folder), called = QString::fromUtf8(name);
        return {"/s/" + in + "/" + called, in, kindOf(called) == Kind::Video, size, date};
    }
    static qint64 day(int year, int month, int day) { return QDateTime(QDate(year, month, day), QTime(12, 0)).toMSecsSinceEpoch(); }
private Q_SLOTS:
    void aFileIsKnownByItsName()
    {
        QCOMPARE(kindOf("IMG_1.HEIC"), Kind::Photo);
        QCOMPARE(kindOf("a.b.Mp4"), Kind::Video);
        QCOMPARE(kindOf("._IMG_1.jpg"), Kind::Nothing);
        QCOMPARE(kindOf("jpg"), Kind::Nothing);
        QCOMPARE(kindOf("letter.pdf"), Kind::Nothing);
        QVERIFY(skipFolder("data", "Android/data"));
        QVERIFY(!skipFolder("data", "Trips/data"));
    }
    void aVideoIsCalledWhatAPersonCalledIt()
    {
        for (const char *name : {"Tape 1", "1994", "Christmas 2019-12-25", "Mum at the lake 003", "Свадьба 2008", "video", "Party.at.ours", "Pia 1234", "24.12.1994", "1994-1996", "1994-12 (2)", "300"})
            QCOMPARE(titleOf(QString::fromUtf8(name) + ".mp4", "a day"), QString::fromUtf8(name));
        for (const char *name : {"IMG_1234.MOV", "IMG_E1234.MOV", "VID_20190704_183005.mp4", "VID-20190704-WA0003.mp4", "20190704_183005(1).mp4", "PXL_20230101_120000123.TS.mp4",
                 "MVI_0042.AVI", "GX010123.MP4", "DSC_0007.MOV", "C0001.MP4", "100_0042.MOV", "RPReplay_Final1577836800.mp4", "WhatsApp Video 2024-01-02 at 12.30.00.mp4", "6F9619FF-8B86-D011-B42D-00CF4FC964FF.mov"})
            QCOMPARE(titleOf(name, "a day"), "a day");
        QCOMPARE(titleOf("IMG_1234.MOV", ""), "IMG_1234");
    }
    void aPhotoSaysWhenItWasTaken()
    {
        const QDateTime taken(QDate(2019, 7, 4), QTime(18, 30, 5));
        QCOMPARE(dateInPhoto(exif(true, "2022:01:01 00:00:00", "2019:07:04 18:30:05")), taken);
        QCOMPARE(dateInPhoto(exif(false, "2022:01:01 00:00:00", "2019:07:04 18:30:05")), taken);
        // A camera whose clock was never set.
        QCOMPARE(dateInPhoto(exif(true, "2019:07:04 18:30:05", "0000:00:00 00:00:00")), taken);
        QVERIFY(!dateInPhoto("no photo at all").isValid());
        // A HEIC may leave out the word before it.
        const QByteArray bare = exif(true, "2022:01:01 00:00:00", "2019:07:04 18:30:05").mid(22);
        QCOMPARE(dateInPhoto(box("ftyp", "heicmif1") + box("mdat", QByteArray(999, 'x') + bare)), taken);
        QVERIFY(!dateInPhoto(box("free", bare)).isValid());
    }
    void aBrokenPhotoIsReadToItsEndAtMost()
    {
        const QByteArray good = exif(true, "2022:01:01 00:00:00", "2019:07:04 18:30:05");
        for (qsizetype i = 0; i <= good.size(); ++i)
            dateInPhoto(QByteArrayView(good).first(i));
        QRandomGenerator dice(1);
        for (int i = 0; i < 20000; ++i) {
            QByteArray bad = good;
            for (int hit = 0; hit < 4; ++hit)
                bad[22 + dice.bounded(int(bad.size()) - 22)] = char(dice.generate());
            dateInPhoto(bad);
        }
    }
    void aVideoSaysWhenItWasTaken()
    {
        const QDateTime taken = QDateTime::fromSecsSinceEpoch(1'600'000'000);
        const QByteArray head = box("mvhd", QByteArray(4, 0) + n(quint32(2082844800LL + 1'600'000'000LL), 4, false) + QByteArray(92, 0));
        QByteArray whole = box("ftyp", "isomiso2avc1mp41") + box("mdat", QByteArray(5000, 'x')) + box("moov", head);
        QBuffer file(&whole);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(dateInVideo(&file), taken);
        QRandomGenerator dice(2);
        for (int i = 0; i < 5000; ++i) {
            QByteArray bad = whole;
            for (int hit = 0; hit < 3; ++hit)
                bad[dice.bounded(2) ? dice.bounded(40) : 5024 + dice.bounded(40)] = char(dice.generate());
            QBuffer broken(&bad);
            QVERIFY(broken.open(QIODevice::ReadOnly));
            dateInVideo(&broken);
        }
    }
    void aNameCanHoldTheDate()
    {
        QCOMPARE(dateInName("IMG_20190704_183005.jpg"), QDateTime(QDate(2019, 7, 4), QTime(18, 30, 5)));
        QCOMPARE(dateInName("PXL_20230704_183005123.MP.jpg"), QDateTime(QDate(2023, 7, 4), QTime(18, 30, 5)));
        QCOMPARE(dateInName("IMG-20200229-WA0001.jpg"), QDateTime(QDate(2020, 2, 29), QTime(12, 0)));
        QCOMPARE(dateInName("Photo 2021-05-06 at 09.08.07.png"), QDateTime(QDate(2021, 5, 6), QTime(9, 8, 7)));
        QCOMPARE(dateInName("2021-05-06 09.08.07.png"), QDateTime(QDate(2021, 5, 6), QTime(9, 8, 7)));
        for (const char *none : {"IMG_1234.jpg", "20190230.jpg", "DSC120190704.jpg", "20991231_120000.jpg", "1999.jpg"})
            QVERIFY2(!dateInName(none).isValid(), none);
    }
    void whatACameraStoredTwiceIsShownOnce()
    {
        const auto kept = withoutTwins({item("a", "IMG_1.HEIC"), item("a", "IMG_1.MOV"), item("a", "IMG_2.MOV"), item("a", "IMG_3.jpg"),
            item("a", "IMG_3.CR2"), item("a", "IMG_4.CR2"), item("a", "IMG_5.jpg"), item("a", "IMG_5.MOV", 0, 90'000'000), item("b", "IMG_1.MOV")});
        QStringList names;
        for (const Item &one : kept)
            names << one.path.mid(3);
        QCOMPARE(names, QStringList({"a/IMG_1.HEIC", "a/IMG_2.MOV", "a/IMG_3.jpg", "a/IMG_4.CR2", "a/IMG_5.jpg", "a/IMG_5.MOV", "b/IMG_1.MOV"}));
    }
    void foldersAreAlbums()
    {
        const auto albums = albumsOf({item("DCIM/100APPLE", "1.jpg", 10), item("DCIM/101APPLE", "2.jpg", 20), item("Trips/Beach", "3.jpg", 90),
            item("Old/Beach", "4.jpg", 5), item("", "5.jpg", 1)}, "All", "Loose", "Camera");
        QStringList said;
        for (const Album &album : albums)
            said << QString("%1|%2|%3").arg(album.name, album.about).arg(album.items.size());
        QCOMPARE(said, QStringList({"All||5", "Beach|Trips|1", "Camera||2", "Beach|Old|1", "Loose||1"}));
        QCOMPARE(albums[0].items.first().path, "/s/Trips/Beach/3.jpg");
        QCOMPARE(albumsOf({item("a", "1.jpg", 1)}, "All", "Loose", "Camera").size(), 1);
        QVERIFY(albumsOf({}, "All", "Loose", "Camera").isEmpty());
    }
    void theGridHasAHeadingForEachMonth()
    {
        QList<Item> items;
        for (int i = 0; i < 7; ++i)
            items << item("a", "x.jpg", day(2024, 6, 20 - i));
        items << item("a", "y.jpg", day(2023, 6, 1));
        QStringList said;
        for (const Row &row : rowsOf(items, 5, QLocale::c()))
            said << QString("%1 %2+%3").arg(row.head).arg(row.first).arg(row.count);
        QCOMPARE(said, QStringList({"June 2024 0+0", " 0+5", " 5+2", "June 2023 7+0", " 7+1"}));
        const auto head = [&](const char *locale) { return rowsOf(items, 5, QLocale(locale)).first().head; };
        QCOMPARE(head("es_ES"), QString("Junio de 2024"));
        QCOMPARE(head("ru_RU"), QString("Июнь 2024"));
        QCOMPARE(head("ja_JP"), QString("2024年6月"));
    }
    // A text without a translation shows up in English in the middle of another language.
    void everyLanguageHasEveryText()
    {
        const auto textOf = [](const QString &path) {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        };
        const QDir here(PHOTOS_DIR);
        QSet<QString> texts;
        for (const char *folder : {"ui", "src"})
            for (const QString &name : QDir(here.filePath(folder)).entryList({"*.qml", "*.cpp", "*.h"})) {
                static const QRegularExpression text("(?:\\btr|qsTr)\\(\"((?:[^\"\\\\]|\\\\.)*)\"\\)");
                for (auto found = text.globalMatch(QString::fromUtf8(textOf(here.filePath(folder) + '/' + name))); found.hasNext();)
                    texts << found.next().captured(1);
            }
        QVERIFY(texts.size() > 30);
        const auto files = QDir(here.filePath("words")).entryList({"*.json"});
        QCOMPARE(files.size(), 11); // English needs none.
        const QByteArray tile = textOf(here.filePath("session/io.github.oncrumpet.photos.desktop"));
        for (const QString &name : files) {
            const auto words = QJsonDocument::fromJson(textOf(here.filePath("words/" + name))).object();
            for (const QString &text : std::as_const(texts)) {
                const QString said = words[text].toString();
                QVERIFY2(!said.isEmpty(), qPrintable(name + " lacks: " + text));
                for (const char *part : {"%1", "%2"})
                    QVERIFY2(text.contains(part) == said.contains(part), qPrintable(name + ": " + said));
            }
            QCOMPARE(words.size(), texts.size());
            for (const char *line : {"Name[", "Comment["})
                QVERIFY2(tile.contains(line + name.section('.', 0, 0).toLatin1() + "]="), qPrintable(name));
        }
    }
};
QTEST_APPLESS_MAIN(ReadTest)
#include "read.moc"
