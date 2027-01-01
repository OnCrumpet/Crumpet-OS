#include "choose.h"
#include "leaving.h"
#include "things.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>
using namespace choose;

class SetupTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void theLastPageIsReadOnlyWhenItAddsUp()
    {
        const QTemporaryDir folder;
        const QString path = folder.filePath("leaving");
        QImage page(7, 3, QImage::Format_ARGB32_Premultiplied);
        page.fill(Qt::darkCyan);
        page.setPixelColor(6, 2, Qt::yellow);
        QVERIFY(leaving::save(page, path));
        QCOMPARE(leaving::load(path), page.convertToFormat(QImage::Format_RGB32));

        const auto holds = [&path](const QByteArray &bytes) {
            QFile file(path);
            return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
        };
        const auto size = [](qint32 width, qint32 height) {
            const leaving::Size both{width, height};
            return QByteArray(reinterpret_cast<const char *>(both.data()), sizeof both);
        };
        for (const QByteArray &wrong : {QByteArray(), QByteArray("abc"), size(1, 1), size(1, 1) + "12345", size(-1, -1) + "1234", size(0, 0), size(65536, 65536), size(9000, 1) + QByteArray(36000, 'x')}) {
            QVERIFY(holds(wrong));
            QVERIFY(leaving::load(path).isNull());
        }
        QVERIFY(leaving::load(folder.path()).isNull());
        QVERIFY(leaving::load(folder.filePath("nothing")).isNull());
        const QString link = folder.filePath("link");
        QVERIFY(leaving::save(page, path) && QFile::link(path, link));
        QVERIFY(leaving::load(link).isNull());
        // Nobody writes into this one, which must not keep it waiting.
        const QString pipe = folder.filePath("pipe");
        QCOMPARE(mkfifo(QFile::encodeName(pipe).constData(), 0600), 0);
        QVERIFY(leaving::load(pipe).isNull());
    }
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
        QCOMPARE(keyboardFor("fr", "CH").layouts, QString("ch(fr)"));
        QCOMPARE(keyboardFor("es", "MX").layouts, QString("latam"));
        // Latin letters first, or a password could not be typed.
        QVERIFY(keyboardFor("ru", "RU").layouts.startsWith("us,"));
        QVERIFY(!keyboardFor("ar", "EG").options.isEmpty());
    }
    void theKeyboardSoldInTheCountryComesFirst()
    {
        QCOMPARE(keyboardsFor("en", "DE"), (QStringList{"de", "us"}));
        QCOMPARE(keyboardsFor("en", "US"), (QStringList{"us"}));
        QCOMPARE(keyboardsFor("de", "DE"), (QStringList{"de", "us"}));
        QCOMPARE(keyboardsFor("de", "FR"), (QStringList{"fr", "de", "us"}));
        QCOMPARE(keyboardsFor("zh", "CN"), (QStringList{"cn", "us"}));
        QCOMPARE(keyboardsFor("zh", "HK"), (QStringList{"us"}));
        QCOMPARE(keyboardsFor("fr", "CA"), (QStringList{"ca", "us"}));
        QCOMPARE(keyboardsFor("fr", "CH"), (QStringList{"ch(fr)", "us"}));
        QCOMPARE(keyboardsFor("en", "GR"), (QStringList{"us,gr", "us"}));
        // The keys of the country, and one's own letters.
        QCOMPARE(keyboardsFor("ar", "DE"), (QStringList{"de,ara", "us,ara", "us"}));
        QCOMPARE(keyboardsFor("hi", "US"), (QStringList{"us,in", "us"}));
        // Or the settings could not say what is in use after another language was chosen.
        QCOMPARE(keyboardsFor("de", "DE", "de,ara"), (QStringList{"de", "us", "de,ara"}));
        QCOMPARE(keyboardsFor("de", "DE", "dk"), (QStringList{"de", "us"}));
        // The list has each of them, or the page would show a line without a name.
        QFile file("/usr/share/X11/xkb/rules/base.lst");
        if (!file.open(QIODevice::ReadOnly))
            QSKIP("There is no list of keyboards here.");
        QStringList known;
        for (const auto &one : layoutsIn(QString::fromUtf8(file.readAll())))
            known << one.id;
        for (int i = QLocale::AnyTerritory + 1; i <= QLocale::LastTerritory; ++i)
            for (const char *language : {"en", "ar", "de", "es", "fr", "hi", "it", "ja", "ko", "pt", "ru", "zh"})
                for (const QString &all : keyboardsFor(language, QLocale::territoryToCode(QLocale::Territory(i))))
                    for (const QString &one : all.split(','))
                        QVERIFY2(known.contains(one), qPrintable(one));
    }
    void theClockIsThatOfTheCountry()
    {
        const auto installed = [](const QString &locale) {
            return QStringList{"en_US.UTF-8", "en_GB.UTF-8", "en_IE.UTF-8", "en_AU.UTF-8", "de_DE.UTF-8", "zh_CN.UTF-8", "zh_TW.UTF-8", "es_ES.UTF-8", "es_IE.UTF-8"}.contains(locale);
        };
        QCOMPARE(localeOf("en", "GB", installed), QString("en_GB.UTF-8"));
        const auto halves = [&](const char *country) { return QLocale(localeOf("en", country, installed).section('.', 0, 0)).timeFormat(QLocale::ShortFormat).contains("AP", Qt::CaseInsensitive); };
        for (const char *country : {"DE", "FR", "SE", "JP", "BR"})
            QVERIFY2(!halves(country), country);
        for (const char *country : {"EG", "CO", "PR"})
            QVERIFY2(halves(country), country);
        QCOMPARE(localeOf("en", "PR", installed), QString("en_US.UTF-8"));
        QCOMPARE(localeOf("en", "CO", installed), QString("en_AU.UTF-8"));
        // Qt knows English in Germany, and would write that of China as in America.
        QCOMPARE(formatsOf("en", "DE", installed).territory(), QLocale::Germany);
        QCOMPARE(formatsOf("en", "CN", installed).territory(), QLocale::Ireland);
        // Others keep their own words and letters.
        QCOMPARE(localeOf("zh", "DE", installed), QString("zh_CN.UTF-8"));
        QCOMPARE(localeOf("es", "DE", installed), QString("es_ES.UTF-8"));

        QCOMPARE(countryOf("en_IE.UTF-8", "DE en_IE.UTF-8\n"), QString("DE"));
        // Changed since by something else, or never kept.
        QCOMPARE(countryOf("fr_FR.UTF-8", "DE en_IE.UTF-8\n"), QString("FR"));
        QCOMPARE(countryOf("en_IE.UTF-8", ""), QString("IE"));
        QCOMPARE(countryOf("en_IE.UTF-8", "nonsense"), QString("IE"));

        const QTemporaryDir device;
        qputenv("CRUMPET_SETTINGS", device.path().toUtf8());
        QVERIFY(!keepCountry("DE", "en_IE.UTF-8").isEmpty()); // no such folder
        QVERIFY(QDir(device.path()).mkdir("setup"));
        QCOMPARE(countryHere(), QString());
        QFile locale(device.filePath("locale.conf"));
        QVERIFY(locale.open(QIODevice::WriteOnly) && locale.write("LANG=en_IE.UTF-8\n") > 0);
        locale.close();
        QCOMPARE(countryHere(), QString("IE"));
        QCOMPARE(keepCountry("DE", "en_IE.UTF-8"), QString());
        QCOMPARE(countryHere(), QString("DE"));
        QCOMPARE(countryKept("fr_FR.UTF-8"), QString("FR"));
        qunsetenv("CRUMPET_SETTINGS");
    }
    void longListsHaveLetters()
    {
        QCOMPARE(initials({"Åland Islands", "Germany (Deutschland)", "Österreich"}, "en"), (QStringList{"A", "G", "O"}));
        // By their sound, as they are sorted.
        QCOMPARE(initials({QStringLiteral("德国")}, "zh"), (QStringList{"D"}));
        QCOMPARE(initials({QStringLiteral("Германия"), "Germany"}, "ru"), (QStringList{QStringLiteral("Г"), "G"}));
        QCOMPARE(countryName("DE", "es"), QString("Alemania"));
    }
    void aPickedKeyboardCanTypeAnAddress()
    {
        QCOMPARE(withLatin("ua").layouts, QString("us,ua"));
        QVERIFY(!withLatin("gr").options.isEmpty());
        QCOMPARE(withLatin("de"), (Keyboard{"de", {}}));
    }
    void variantsHaveAListOfTheirOwn()
    {
        QCOMPARE(apart("us,ch(fr)"), (std::pair<QString, QString>{"us,ch", ",fr"}));
        QCOMPARE(apart("de"), (std::pair<QString, QString>{"de", ""}));
        QCOMPARE(together("us,ch", ",fr"), QString("us,ch(fr)"));
        QCOMPARE(together("de", ""), QString("de"));
    }
    void layoutsAreReadFromTheList()
    {
        const auto found = layoutsIn("! model\n  pc101  Generic\n! layout\n  us   English (US)\n  custom  A user-defined custom Layout\n  de   German\n! variant\n  chr  us: Cherokee\n");
        QCOMPARE(found.size(), 2);
        QCOMPARE(found[1].id, QString("de"));
        QCOMPARE(found[0].name, QString("English (US)"));
        const auto swiss = layoutsIn("! layout\n  ch  German (Switzerland)\n! variant\n  fr              ch: French (Switzerland)\n  fr  ca: Another\n");
        QCOMPARE(swiss.size(), 2);
        QCOMPARE(swiss[0].id, QString("ch(fr)"));
        QCOMPARE(swiss[0].name, QString("French (Switzerland)"));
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
        QVERIFY(things::hasTvRemote("I: Bus=001e Vendor=0000 Product=0000 Version=0001\nN: Name=\"vc4-hdmi-0\"\n"));
        QVERIFY(!things::hasTvRemote("I: Bus=0003 Vendor=001e Product=0001 Version=0001\nN: Name=\"A Mouse\"\n"));
    }
    void anOldControllerIsOneToo()
    {
        const QString one = "I: Bus=0003 Vendor=0079 Product=0011 Version=0110\nN: Name=\"USB Joystick\"\nP: Phys=usb-0000:00:14.0-1/input0\nB: PROP=0\nB: KEY=%1 0 0 0 0\n\n";
        const auto found = things::in(one.arg("fff00000000"));
        QCOMPARE(found.size(), 1);
        QCOMPARE(found[0].kind, QString("controller"));
        QVERIFY(things::in(one.arg("100000000")).isEmpty()); // one button, as a foot switch has
    }
    void twoOfTheSameControllerAreTwo()
    {
        const QString one = "I: Bus=0003 Vendor=054c Product=0ce6 Version=0111\nN: Name=\"A Controller\"\nP: Phys=usb-0000:00:14.0-%1/input3\nB: PROP=0\nB: KEY=7fdb000000000000 0 0 0 0\n\n";
        QCOMPARE(things::in(one.arg(1) + one.arg(2)).size(), 2);
        QCOMPARE(things::in(one.arg(1) + one.arg(1)).size(), 1);
    }
    void chineseSignsByTheirSound()
    {
        const auto alone = [](const QString &sound, bool traditional) { return choose::signsFor(sound, traditional, "/nowhere"); };
        const auto first = alone("zhangwei", false);
        QCOMPARE(first.letters.first(), 5);
        QVERIFY(first.signs.contains(QStringLiteral("张")) && !first.signs.contains(QStringLiteral("張")));
        QVERIFY(choose::signsFor("zhang", true).signs.contains(QStringLiteral("張")));
        QVERIFY(choose::signsFor("lv", false).signs.contains(QStringLiteral("吕")));
        // Read differently as a family name.
        QVERIFY(choose::signsFor("zeng", false).signs.contains(QStringLiteral("曾")));
        QCOMPARE(alone("xi'an", false).letters.first(), 3);
        // What many names have comes first.
        QCOMPARE(choose::signsFor("li", false).signs.first(), QStringLiteral("李"));
        QCOMPARE(choose::signsFor("chen", true).signs.first(), QStringLiteral("陳"));
        // Common ones before rare ones, and something while a sound has only begun.
        QVERIFY(choose::signsFor("li", false).signs.indexOf(QStringLiteral("李")) < choose::signsFor("li", false).signs.indexOf(QStringLiteral("俪")));
        QVERIFY(!choose::signsFor("zh", false).signs.isEmpty());
        QVERIFY(choose::signsFor(QString(), false).signs.isEmpty());
    }
    void chineseWordsByTheirSound()
    {
        const auto words = [](const QString &sound, bool traditional = false) { return choose::signsFor(sound, traditional, HOME_DIR "/chinese"); };
        const auto takes = [&](const QString &sound, const QString &word) { const auto found = words(sound); const auto at = found.signs.indexOf(word); return at < 0 ? -1 : found.letters[at]; };
        QCOMPARE(words("jingju").signs.first(), QStringLiteral("京剧"));
        QCOMPARE(words("jingju", true).signs.first(), QStringLiteral("京劇"));
        QCOMPARE(words("xi'an").signs.first(), QStringLiteral("西安"));
        QCOMPARE(takes("xi'an", QStringLiteral("西安")), 5);
        // A name that no list has.
        QVERIFY(words("lindan").signs.mid(0, 3).contains(QStringLiteral("林丹")));
        QCOMPARE(takes("lindan", QStringLiteral("林丹")), 6);
        QVERIFY(words("zhangwei").signs.mid(0, 4).contains(QStringLiteral("张伟")));
        // Not yet all of it, only the first letters, and more than one word.
        QVERIFY(words("zhongg").signs.mid(0, 3).contains(QStringLiteral("中国")));
        QCOMPARE(takes("zhongg", QStringLiteral("中国")), 6);
        QCOMPARE(words("zg").signs.first(), QStringLiteral("中国"));
        QVERIFY(words("nh").signs.mid(0, 9).contains(QStringLiteral("你好")));
        QVERIFY(words("aq").signs.mid(0, 3).contains(QStringLiteral("安全")));
        QVERIFY(words("zhangyimou").signs.contains(QStringLiteral("张艺谋")));
        QCOMPARE(words("wangxiaoming").signs.first(), QStringLiteral("王小明"));
        QCOMPARE(words("zhanlue").signs.first(), QStringLiteral("战略"));
        QCOMPARE(takes("nuerha", QStringLiteral("努尔哈")), 6);
        QCOMPARE(takes("nuerhaxinwen", QStringLiteral("努尔哈")), 6);
        QCOMPARE(takes("lu'erxinwen", QStringLiteral("鲁尔")), 5);
        // What is taken without being asked: only what can be read as whole words. Names and words in Latin letters stay.
        const auto whole = [](const QString &sound) { return choose::wholeWords(sound, false, HOME_DIR "/chinese"); };
        QCOMPARE(whole("lindan"), QStringLiteral("林丹"));
        QCOMPARE(whole("jingju"), QStringLiteral("京剧"));
        QCOMPARE(whole("jingjuxinwen"), QStringLiteral("京剧新闻"));
        QCOMPARE(whole("xi'an"), QStringLiteral("西安"));
        QCOMPARE(whole("li").size(), 1);
        QCOMPARE(whole("wodeyinyue"), QStringLiteral("我的音乐"));
        QCOMPARE(whole("tingyinyue"), QStringLiteral("听音乐"));
        QCOMPARE(whole("haokandedianying"), QStringLiteral("好看的电影"));
        for (const auto &latin : {"nba", "cnn", "bbc", "abc", "pc", "game", "music", "data", "tesla", "mario", "pokemon", "pop", "batman", "netflix", "youtube", "disney", "iphone", "demo", "zhon", "zg", "'"})
            QVERIFY2(whole(latin).isEmpty(), qPrintable(latin + QStringLiteral(": ") + whole(latin)));
        for (const auto &sound : {"zhangwe", "xi'an", "lindan", "zh", "xian"})
            QVERIFY2(choose::isSounds(sound, false), sound);
        for (const auto &latin : {"disney", "iphone", "netflix", "hbo"})
            QVERIFY2(!choose::isSounds(latin, false), latin);
        // A whole sound is a sign first, and only then a word that is read so.
        for (const auto &sound : {"lian", "yuan", "xian", "jie", "tian", "lue"})
            QCOMPARE(words(sound).signs.first().size(), 1);
        QVERIFY(words("xian").signs.mid(0, 5).contains(QStringLiteral("西安")));
        QCOMPARE(words("lian").signs.count(QStringLiteral("连")), 1);
        QCOMPARE(takes("jingjuxinwen", QStringLiteral("京剧")), 6);
        QCOMPARE(takes("xi'anxinwen", QStringLiteral("西安")), 5);
        // Single signs are still there, and each says how much it stands for.
        QCOMPARE(takes("lindan", QStringLiteral("林")), 3);
        QCOMPARE(words("wo").signs.indexOf(QStringLiteral("我")) < 4, true);
        for (const auto &sound : {"a", "zhongguo", "q", "xx", "'", "zz'", "lv", "wsdnmgr"}) {
            const auto found = words(sound);
            QCOMPARE(found.signs.size(), found.letters.size());
            for (const int letters : found.letters)
                QVERIFY(letters > 0 && letters <= qsizetype(strlen(sound)));
        }
    }
    /// The search needs them in this order, and would lose words without a sound.
    void theListsOfChineseWordsAreWhole()
    {
        for (const bool traditional : {false, true}) {
            QFile file(traditional ? HOME_DIR "/chinese/hant.txt" : HOME_DIR "/chinese/hans.txt");
            QVERIFY(file.open(QIODevice::ReadOnly));
            const auto lines = file.readAll().split('\n');
            QVERIFY(lines.size() > 50000 && lines.last().isEmpty());
            static const QRegularExpression form(QStringLiteral("^([123]?[a-z]+|3) [0-9]( [一-鿿]+)+$"));
            for (qsizetype i = 0; i + 1 < lines.size(); ++i) {
                QVERIFY2(form.match(QString::fromUtf8(lines[i])).hasMatch(), lines[i].constData());
                QVERIFY2(!i || lines[i - 1].first(lines[i - 1].indexOf(' ')) < lines[i].first(lines[i].indexOf(' ')), lines[i].constData());
                // Enough of them to see each part of the file.
                if (i % 50 || !QChar::fromLatin1(lines[i][0]).isLetter())
                    continue;
                const auto parts = QString::fromUtf8(lines[i]).split(u' ');
                const auto found = choose::signsFor(parts[0], traditional, HOME_DIR "/chinese").signs;
                QVERIFY2(std::all_of(parts.begin() + 2, parts.end(), [&](const QString &word) { return found.count(word) == 1; }), lines[i].constData());
            }
        }
    }
    // Device::inWords() knows what the commands say by how it begins.
    void whatTheCommandsSayIsKnown()
    {
        const QDir system(home.filePath("../mkosi.extra/usr"));
        if (!system.exists())
            QSKIP("Only the home screen is here, not the system.");
        QFile device(home.filePath("src/device.cpp"));
        QVERIFY(device.open(QIODevice::ReadOnly));
        const QString source = QString::fromUtf8(device.readAll());
        QMap<QString, QString> says;
        for (const char *name : {"bin/crumpet-os-update", "bin/crumpet-os-reset", "bin/crumpet-os-switch", "lib/crumpet-os/updater"}) {
            QFile file(system.filePath(name));
            QVERIFY(file.open(QIODevice::ReadOnly));
            says[name] = QString::fromUtf8(file.readAll());
        }
        // Which of them say it. One that is worded anew in one place only would show in English.
        const QMap<QString, int> places = {{"Nothing was changed: this needs the PIN", 1}, {"Nothing was erased: this needs the PIN", 1},
            {"The system is already being changed", 2}, {"This can only be done by someone at the device", 3},
            {"This version was just installed and is still being checked", 2}, {"This system is not there any more", 1}, {"This device does not let another system be chosen", 1}};
        static const QRegularExpression known("\\{\"([^\"]+)\"_L1, Device::tr");
        int count = 0;
        for (auto found = known.globalMatch(source); found.hasNext(); ++count) {
            const QString text = found.next().captured(1);
            const auto in = std::count_if(says.cbegin(), says.cend(), [&](const QString &one) { return one.contains('"' + text) || one.contains(":-" + text); });
            QVERIFY2(in == places.value(text), qPrintable(QString("%1 commands say: %2").arg(in).arg(text)));
        }
        QCOMPARE(count, 7);
    }
    // A text without a translation shows up in English in the middle of another language.
    void everyLanguageHasEveryText()
    {
        QStringList texts = textsIn({"setup/Setup.qml", "setup/SoundPage.qml", "src/sound.cpp", "setup/src/setup.cpp", "ui/Keyboard.qml", "ui/Lines.qml", "src/network.cpp", "src/bluetooth.cpp"});
        // Setup() reads these from every file itself.
        texts << "Choose your language" << "Is your remote not paired yet? For now, plug in a USB keyboard, mouse or controller. You can pair the remote a few steps later."
              << "To hear what is on the screen, press Back three times." << "To hear what is on the screen, press Escape three times."
              << "Up and down move, OK or Enter chooses.";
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
    // So do the screens of an install stick.
    void theInstallerHasThemToo()
    {
        haveAll(textsIn({"install/Install.qml", "install/DiskBar.qml", "setup/src/setup.cpp", "ui/Lines.qml"}), {"setup/words", "install/words"});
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
                texts << found.next().captured(1).replace("\\\"", "\"");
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
