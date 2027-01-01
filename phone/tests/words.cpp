// A text without a translation shows up in English in the middle of another language. And a file of the TV's with the
// name of one of the phone's is taken instead of it.
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTest>

class WordsTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    // Whoever is not in this list shows nothing on a phone, or only on the TV.
    void theHomeScreenHasEveryText()
    {
        QStringList files{"home/setup/src/setup.cpp"};
        for (const char *name : {"agent", "apps", "bluetooth", "device", "network", "news", "notices", "question", "sound", "windows"})
            files << QString("home/src/%1.cpp").arg(name);
        files << in("phone/ui") << in("phone/src");
        haveAll(textsIn(files, "(?:\\btr|qsTr)"), {"home/setup/words", "home/words", "phone/words"});
    }
    void theWeatherHasEveryText()
    {
        haveAll(textsIn(in("phone/weather/ui"), "qsTr"), {"home/setup/words", "home/words", "home/weather/words", "phone/words"});
    }
    void theEmergencyPageHasEveryText()
    {
        haveAll(textsIn(in("phone/emergency/ui"), "qsTr"), {"phone/emergency/words"});
    }
    // KDE's locker shows it, so it has none of the others' words.
    void theLockScreenHasThemToo()
    {
        const QStringList files = in("phone/lock/contents/lockscreen");
        haveAll(textsIn(files, "Say\\.it"), {"phone/lock/words"});
        QCOMPARE(textsIn(files, "qsTr"), QStringList());
    }
    // The phone's files have `import "../ui"`, and what is imported goes before what lies beside them. Its home screen
    // did not start once, as the TV had got an Ask.qml too. Main.qml is only opened by its address.
    void noFileOfTheTvHasTheSameName()
    {
        const QStringList names = QDir(root.filePath("phone/ui")).entryList({"*.qml"});
        QVERIFY(names.size() > 15);
        for (const QString &name : names)
            if (name != "Main.qml")
                QVERIFY2(!QFile::exists(root.filePath("home/ui/" + name)), qPrintable(name));
    }

private:
    const QDir root{ROOT_DIR};
    QStringList in(const QString &folder)
    {
        QStringList files;
        for (const QString &name : QDir(root.filePath(folder)).entryList({"*.qml", "*.cpp"}))
            files << folder + '/' + name;
        return files;
    }
    QStringList textsIn(const QStringList &files, const char *call)
    {
        QStringList texts;
        const QRegularExpression text(QString(call) + "\\(\"((?:[^\"\\\\]|\\\\.)*)\"\\)");
        for (const QString &path : files) {
            QFile file(root.filePath(path));
            if (!file.open(QIODevice::ReadOnly))
                qFatal() << "Cannot read" << path;
            for (auto found = text.globalMatch(QString::fromUtf8(file.readAll())); found.hasNext();)
                texts << found.next().captured(1).replace("\\n", "\n").replace("\\\"", "\"");
        }
        return texts;
    }
    void haveAll(const QStringList &texts, const QStringList &folders)
    {
        QVERIFY(texts.size() > 15);
        const auto files = QDir(root.filePath(folders.last())).entryList({"*.json"});
        QCOMPARE(files.size(), 11); // English needs none.
        for (const QString &name : files) {
            QJsonObject words;
            for (const QString &folder : folders) {
                QFile file(root.filePath(folder + '/' + name));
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
QTEST_GUILESS_MAIN(WordsTest)
#include "words.moc"
