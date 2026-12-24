#include "choose.h"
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
        QCOMPARE(cityOf("America/Argentina/Buenos_Aires"), QString("Buenos Aires"));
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
    // A text without a translation shows up in English in the middle of another language.
    void everyLanguageHasEveryText()
    {
        QStringList texts;
        const QDir home(HOME_DIR);
        for (const char *path : {"setup/Setup.qml", "setup/src/setup.cpp", "ui/Keyboard.qml", "src/network.cpp"}) {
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
