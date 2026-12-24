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
        QStringList texts = textsIn({"setup/Setup.qml", "setup/src/setup.cpp", "ui/Keyboard.qml", "src/network.cpp"});
        texts << "Choose your language"; // Setup() reads this one from every file itself.
        haveAll(texts, {"setup/words"});
    }
    // The home screen reads the setup's words as well, and has files for the rest.
    void theHomeScreenHasThemToo()
    {
        QStringList files;
        for (const char *folder : {"ui", "src"})
            for (const QString &name : QDir(home.filePath(folder)).entryList({"*.qml", "*.cpp"}))
                // The names of keys are for a list of shortcuts, which the TV does not show.
                if (name != "keys.cpp")
                    files << QString(folder) + '/' + name;
        haveAll(textsIn(files), {"setup/words", "words"});
    }

private:
    const QDir home{HOME_DIR};
    QStringList textsIn(const QStringList &files)
    {
        QStringList texts;
        for (const QString &path : files) {
            QFile file(home.filePath(path));
            if (!file.open(QIODevice::ReadOnly))
                qFatal() << "Cannot read" << path;
            static const QRegularExpression text("(?:\\btr|qsTr)\\(\"((?:[^\"\\\\]|\\\\.)*)\"\\)");
            for (auto found = text.globalMatch(QString::fromUtf8(file.readAll())); found.hasNext();)
                texts << found.next().captured(1);
        }
        return texts;
    }
    void haveAll(const QStringList &texts, const QStringList &folders)
    {
        QVERIFY(texts.size() > 20);
        const auto files = QDir(home.filePath(folders.last())).entryList({"*.json"});
        QCOMPARE(files.size(), 11); // English needs none.
        for (const QString &name : files) {
            QJsonObject words;
            for (const QString &folder : folders) {
                QFile file(home.filePath(folder + '/' + name));
                QVERIFY(file.open(QIODevice::ReadOnly));
                const QJsonObject more = QJsonDocument::fromJson(file.readAll()).object();
                QVERIFY2(!more.isEmpty(), qPrintable(folder + '/' + name + " cannot be read"));
                for (auto one = more.begin(); one != more.end(); ++one)
                    words.insert(one.key(), one.value());
            }
            for (const QString &text : texts) {
                const QString said = words[text].toString();
                QVERIFY2(!said.isEmpty(), qPrintable(name + " lacks: " + text));
                for (const char *place : {"%1", "%2", "%3"})
                    QVERIFY2(said.contains(place) == text.contains(place), qPrintable(name + " loses " + place + " in: " + text));
            }
        }
    }
};
QTEST_GUILESS_MAIN(SetupTest)
#include "test.moc"
