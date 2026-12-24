#include "choose.h"
#include "things.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTest>
using namespace choose;

class SetupTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void aCountryHasItsZones()
    {
        const QString tab = "# comment\nCA\t+4744-05243\tAmerica/St_Johns\tNewfoundland\nCA\t+4339-07923\tAmerica/Toronto\tEastern - ON, QC (most areas)\nDE\t+5230+01322\tEurope/Berlin\n";
        QCOMPARE(zonesOf(tab, "CA"), QStringList({"America/Toronto", "America/St_Johns"}));
        QCOMPARE(zonesOf(tab, "DE"), QStringList({"Europe/Berlin"}));
        QCOMPARE(zonesOf(tab, ""), QStringList());
        // Most Canadians, Australians and so on should find theirs without a search.
        QCOMPARE(zonesOf("AU\t-3133+15905\tAustralia/Lord_Howe\tLord Howe Island\nAU\t-3352+15113\tAustralia/Sydney\tNew South Wales (most areas)\nAU\t-2728+15302\tAustralia/Brisbane\tQueensland (most areas)\n", "AU").first(), QString("Australia/Sydney"));
        QCOMPARE(zonesOf("RU\t+5443+02030\tEurope/Kaliningrad\tMSK-01\nRU\t+554521+0373704\tEurope/Moscow\tMSK+00\n", "RU").first(), QString("Europe/Moscow"));
        QCOMPARE(cityOf("America/Argentina/Buenos_Aires", "en"), QString("Buenos Aires"));
        QCOMPARE(cityOf("America/New_York", "en"), QString("New York"));
        QCOMPARE(cityOf("America/Indiana/Knox", "en"), QString("Knox"));
        QCOMPARE(cityOf("Asia/Shanghai", "zh"), QString("上海"));
        QCOMPARE(cityOf("Europe/Moscow", "ru"), QString("Москва"));
    }
    void aKeyboardFitsWhereSomeoneLives()
    {
        QCOMPARE(keyboardFor("fr", "CA").layouts, QString("ca"));
        QCOMPARE(keyboardFor("fr", "FR").layouts, QString("fr"));
        QCOMPARE(keyboardFor("en", "CA").layouts, QString("us"));
        QCOMPARE(keyboardFor("de", "CH").layouts, QString("ch"));
        QCOMPARE(keyboardFor("es", "MX").layouts, QString("latam"));
        // Latin letters first, or a password could not be typed.
        QVERIFY(keyboardFor("ru", "RU").layouts.startsWith("us,"));
        QVERIFY(!keyboardFor("ar", "EG").options.isEmpty());
    }
    void layoutsAreReadFromTheList()
    {
        const auto found = layoutsIn("! model\n  pc101  Generic\n! layout\n  us   English (US)\n  custom  A user-defined custom Layout\n  de   German\n! variant\n  chr  us: Cherokee\n");
        QCOMPARE(found.size(), 2);
        QCOMPARE(found[1].id, QString("de"));
        QCOMPARE(found[0].name, QString("English (US)"));
    }
    void whatIsPluggedInIsKnown()
    {
        const auto found = things::in(
            "I: Bus=0019 Vendor=0000 Product=0001 Version=0000\nN: Name=\"Power Button\"\nB: PROP=0\nB: EV=3\nB: KEY=10000000000000 0\n\n"
            "I: Bus=0011 Vendor=0001 Product=0001 Version=ab41\nN: Name=\"AT Translated Set 2 keyboard\"\nB: PROP=0\nB: EV=120013\nB: KEY=402000000 3803078f800d001 feffffdfffefffff fffffffffffffffe\n\n"
            "I: Bus=0003 Vendor=0627 Product=0001 Version=0001\nN: Name=\"A Mouse\"\nB: PROP=0\nB: EV=17\nB: KEY=70000 0 0 0 0\nB: REL=903\n\n"
            "I: Bus=0005 Vendor=045e Product=0b13 Version=0515\nN: Name=\"Xbox Wireless Controller\"\nB: PROP=0\nB: KEY=7fff000000000000 0 0 0 0\n\n"
            "I: Bus=0018 Vendor=0000 Product=0000 Version=0000\nN: Name=\"A Touch Screen\"\nB: PROP=2\nB: KEY=400 0 0 0 0 0\n\n"
            "I: Bus=0018 Vendor=0000 Product=0000 Version=0000\nN: Name=\"A Touch Screen\"\nB: PROP=2\nB: KEY=400 0 0 0 0 0\n");
        QCOMPARE(found.size(), 4);
        QCOMPARE(found[0].kind, QString("keyboard"));
        QCOMPARE(found[1].kind, QString("mouse"));
        QCOMPARE(found[2].kind, QString("controller"));
        QVERIFY(found[2].wireless && !found[3].wireless);
        QCOMPARE(found[3].kind, QString("touch"));
    }
    // A text without a translation shows up in English in the middle of another language.
    void everyLanguageHasEveryText()
    {
        QStringList texts;
        const QDir home(HOME_DIR);
        for (const char *path : {"setup/Setup.qml", "setup/src/setup.cpp", "ui/Keyboard.qml", "src/network.cpp", "src/bluetooth.cpp"}) {
            QFile file(home.filePath(path));
            QVERIFY(file.open(QIODevice::ReadOnly));
            static const QRegularExpression text("(?:\\btr|qsTr)\\(\"((?:[^\"\\\\]|\\\\.)*)\"\\)");
            for (auto found = text.globalMatch(QString::fromUtf8(file.readAll())); found.hasNext();)
                texts << found.next().captured(1);
        }
        texts << "Choose your language"; // Setup() reads this one from every file itself.
        QVERIFY(texts.size() > 20);
        const auto files = QDir(home.filePath("setup/words")).entryList({"*.json"});
        QCOMPARE(files.size(), 11); // English needs none.
        for (const QString &name : files) {
            QFile file(home.filePath("setup/words/" + name));
            QVERIFY(file.open(QIODevice::ReadOnly));
            const QJsonObject words = QJsonDocument::fromJson(file.readAll()).object();
            for (const QString &text : std::as_const(texts)) {
                const QString said = words[text].toString();
                QVERIFY2(!said.isEmpty(), qPrintable(name + " lacks: " + text));
                QVERIFY2(said.contains("%1") == text.contains("%1"), qPrintable(name + " loses %1 in: " + text));
            }
        }
    }
};
QTEST_GUILESS_MAIN(SetupTest)
#include "test.moc"
