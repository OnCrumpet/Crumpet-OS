#include "../src/aloud.h"
#include "../src/cec.h"
#include "../src/decide.h"
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
using namespace decide;

class DecideTest : public QObject
{
    Q_OBJECT
    const QString market = "io.github.oncrumpet.market", browser = "io.github.oncrumpet.browser";
private Q_SLOTS:
    // With a pretend program and a pretend download, as neither may need the internet here.
    void aNaturalVoiceComesSpeaksAndGoes()
    {
        QStandardPaths::setTestModeEnabled(true);
        QTemporaryDir made;
        const auto write = [&](const QString &name, const QByteArray &what) {
            QFile file(made.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(what);
            file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        };
        write("voices", "# A note\nde voice.onnx 2 sum https://example.org/a\nde words 98 sum https://example.com/b */x 3\nfr voice.onnx 2 sum https://example.org/c\n");
        write("get", "#!/bin/sh\nh=$XDG_DATA_HOME/voices/$1; [ -f $XDG_DATA_HOME/net ] || exit 1; mkdir -p $h; echo a > $h/voice.onnx\n");
        write("piper", "#!/bin/sh\nwhile read -r line; do [ \"$line\" != stop ] || exit 1; [ \"$line\" != hang ] || exec sleep 60; echo \"$line\" >> \"$0.said\"; echo /nowhere.wav; done\n");
        const auto said = [&] { QFile file(made.filePath("piper.said")); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
        Natural natural(made.path(), made.filePath("voices/").chopped(1));
        natural.want("de", false);
        QCOMPARE(natural.size("de"), 100);
        QCOMPARE(natural.size("ko"), 0);
        // Without internet it stays wanted.
        QSignalSpy arrived(&natural, &Natural::arrived), broke(&natural, &Natural::broke), over(&natural, &Natural::said);
        natural.want("de", true);
        QTRY_VERIFY(!natural.fetching("de"));
        QVERIFY(natural.wanted("de") && !natural.here("de") && !natural.failed("de"));
        QCOMPARE(arrived.size(), 0);
        QFile::remove(made.filePath("voices"));
        write("net", "");
        natural.goOn("de");
        // Another one meanwhile comes after it.
        natural.want("fr", true);
        QTRY_COMPARE(arrived.size(), 2);
        QVERIFY(natural.here("de") && natural.here("fr"));
        QCOMPARE(natural.from("de"), "example.org, example.com");
        // Emptied by a power cut, it is not taken for a voice.
        QFile there(made.filePath("voices/de/voice.onnx"));
        QVERIFY(there.resize(0));
        QVERIFY(!natural.here("de"));
        QVERIFY(there.resize(2));
        natural.say("One.\nTwo.", "de");
        QTRY_COMPARE(said(), QByteArray("One.\nTwo.\n"));
        QTRY_VERIFY(over.size() > 0);
        // What it could not say is handed on.
        natural.say("Three.\nstop\nFour.", "de");
        QTRY_COMPARE(broke.size(), 1);
        QCOMPARE(broke[0][0].toString(), QString("stop\nFour."));
        // One that hangs is given up, and it comes back with the next text.
        natural.patience = 50;
        natural.say("Five.\nhang", "de");
        QTRY_COMPARE(broke.size(), 2);
        QCOMPARE(broke[1][0].toString(), QString("hang"));
        over.clear();
        natural.say("Six.", "de");
        QTRY_COMPARE(over.size(), 1);
        QVERIFY(said().endsWith("Five.\nSix.\n"));
        QVERIFY(!natural.hush());
        natural.want("fr", false);
        natural.want("de", false);
        QVERIFY(!natural.here("de"));
    }
    void aLongTextIsSaidInPieces()
    {
        QCOMPARE(Natural::pieces("One.\n\nTwo."), (QStringList{"One.", "Two."}));
        const QString sentence = QString("word ").repeated(20).trimmed() + ". ";
        const QStringList some = Natural::pieces(sentence.repeated(4));
        QCOMPARE(some.size(), 4);
        QVERIFY(some[0].endsWith("word."));
        // Without a place to pause, or with letters that take two units.
        for (const QString &text : {QString("a").repeated(100000), QString::fromUtf8("a😀").repeated(5000), QString("a b ").repeated(5000)}) {
            const QStringList all = Natural::pieces(text);
            QVERIFY(all.size() >= 5 && all.size() <= 8);
            for (const QString &one : all)
                QVERIFY(!one.isEmpty() && one.size() <= 200 && !one.back().isHighSurrogate());
        }
    }
    void theVoiceHasNamesOfItsOwn()
    {
        QCOMPARE(Aloud::voice("de_AT"), "de");
        QCOMPARE(Aloud::voice("en"), "en-us");
        QCOMPARE(Aloud::voice("zh_CN"), "cmn");
        QVERIFY(Aloud::speaks("pt_BR"));
        QVERIFY(!Aloud::speaks("ja_JP"));
    }
    void theVoiceNamesASignThatStandsAlone()
    {
        QCOMPARE(Aloud::marked("The password.\n-."), "The password.\n<say-as interpret-as=\"tts:char\">-</say-as>");
        QCOMPARE(Aloud::marked("?"), "<say-as interpret-as=\"tts:char\">?</say-as>");
        QCOMPARE(Aloud::marked("<."), "<say-as interpret-as=\"tts:char\">&lt;</say-as>");
        QCOMPARE(Aloud::marked("a.\nTom & Jerry."), "a.\nTom &amp; Jerry.");
    }
    void theVoiceGetsItsTextMarked()
    {
        const QTemporaryDir folder;
        QFile voice(folder.filePath("espeak-ng"));
        QVERIFY(voice.open(QIODevice::WriteOnly));
        voice.write("#!/bin/sh\n{ echo \"$*\"; cat; } > \"$0.new\"; mv \"$0.new\" \"$0.heard\"\n");
        voice.close();
        QVERIFY(voice.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        const QByteArray path = qgetenv("PATH"), config = qgetenv("XDG_CONFIG_HOME");
        qputenv("PATH", QFile::encodeName(folder.path()) + ':' + path);
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(folder.path()));
        Aloud aloud;
        qputenv("PATH", path);
        qputenv("XDG_CONFIG_HOME", config);
        aloud.setOn(true);
        aloud.say("-.");
        QFile heard(voice.fileName() + ".heard");
        qputenv("PATH", path);
        QTRY_VERIFY(heard.exists());
        QVERIFY(heard.open(QIODevice::ReadOnly));
        const QByteArray all = heard.readAll();
        QVERIFY2(all.contains(" -m ") && all.contains("<say-as"), all.constData());
    }
    void theVoiceSaysWhenItIsDone()
    {
        // Writes down what it was told, and is a little slower with a long text.
        QTemporaryDir folder;
        QFile voice(folder.filePath("espeak-ng"));
        QVERIFY(voice.open(QIODevice::WriteOnly));
        voice.write("#!/bin/sh\ntext=$(cat)\necho \"$2 $text\" >> \"${0%/*}/heard\"\n[ \"$text\" != long ] || exec sleep 60\n");
        voice.close();
        voice.setPermissions(QFile::ReadOwner | QFile::ExeOwner);
        const QByteArray path = qgetenv("PATH");
        qputenv("PATH", folder.path().toUtf8() + ':' + path);
        const auto heard = [&] { QFile file(folder.filePath("heard")); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
        QStandardPaths::setTestModeEnabled(true);
        Aloud aloud;
        QSignalSpy said(&aloud, &Aloud::said);
        aloud.setOn(true);
        aloud.say("one", "de");
        QTRY_COMPARE(said.count(), 1);
        QCOMPARE(heard(), "de one\n");
        // Cut off, only the last one is said to be done.
        aloud.say("long", "de");
        QTRY_VERIFY(heard().contains("long"));
        aloud.say("two", "de");
        QTRY_COMPARE(said.count(), 2);
        QVERIFY(heard().endsWith("de two\n"));
        // Silenced is done as well, or whatever waits for it would wait for ever.
        aloud.say("long", "de");
        QTRY_COMPARE(heard().count("long"), 2);
        aloud.hush();
        QTRY_COMPARE(said.count(), 3);
        // Without a voice it says so once, and again when it was switched on again.
        aloud.say("a", "ja");
        aloud.say("b", "ja");
        QTRY_VERIFY(said.count() >= 5);
        QCOMPARE(heard().count("no voice"), 1);
        aloud.setOn(false);
        aloud.setOn(true);
        aloud.say("c", "ja");
        QTRY_COMPARE(heard().count("no voice"), 2);
        // Taking away the only voice of a language is turning it off.
        aloud.setLanguage("de");
        aloud.setNatural(false);
        QVERIFY(aloud.on());
        aloud.setLanguage("ja");
        aloud.setNatural(false);
        QVERIFY(!aloud.on());
        qputenv("PATH", path);
    }
    void whatCameWithTheSystemIsATool()
    {
        const auto place = [](const App &app, QStringList home = {}, QStringList removed = {}) { return placeOf(app, home, removed); };
        QCOMPARE(place({"assistant", "/usr/share/applications/assistant.desktop"}), Place::Tool);
        QCOMPARE(place({market, "/usr/share/applications/m.desktop"}), Place::Home);
        QCOMPARE(place({"io.github.oncrumpet.photos", "/usr/share/applications/p.desktop"}), Place::Home);
        QCOMPARE(place({"org.example.Films", "/var/lib/flatpak/exports/share/applications/f.desktop"}), Place::Home);
        QCOMPARE(place({"org.example.Films", "/var/lib/flatpak/f.desktop"}, {}, {"org.example.Films"}), Place::Other);
        // Someone who wants a tool on the home row may have it there.
        QCOMPARE(place({"assistant", "/usr/share/applications/assistant.desktop"}, {"assistant"}), Place::Home);
        QCOMPARE(place({"secret", "/var/x", true}), Place::Nowhere);
        QCOMPARE(place({"io.github.oncrumpet.home.try", "/usr/share/x"}), Place::Nowhere);
        QCOMPARE(place({"htop", "/var/x", false, true}), Place::Tool);
    }
    void theRowKeepsItsOrder()
    {
        QCOMPARE(arrange({}, {"films", browser, market}, {}), QStringList({market, browser, "films"}));
        QCOMPARE(arrange({"films", market, "gone", "films"}, {"new", "films", market, browser}, {browser}), QStringList({"films", market, "new"}));
    }
    void aDateNeedsNoYear()
    {
        QCOMPARE(withoutYear("dddd, MMMM d, yyyy"), QString("dddd, MMMM d"));
        QCOMPARE(withoutYear("dddd d MMMM yyyy"), QString("dddd d MMMM"));
        QCOMPARE(withoutYear("dddd, d 'de' MMMM 'de' yyyy"), QString("dddd, d 'de' MMMM"));
        QCOMPARE(withoutYear("dddd, d MMMM yyyy 'г'."), QString("dddd, d MMMM"));
        QCOMPARE(withoutYear("yyyy年M月d日dddd"), QString("M月d日dddd"));
        QCOMPARE(withoutYear("yyyy년 M월 d일 dddd"), QString("M월 d일 dddd"));
        QCOMPARE(withoutYear("yyyy'年'M'月'd'日'dddd"), QString("M'月'd'日'dddd"));
    }
    void movingStopsAtTheEnds()
    {
        QCOMPARE(moved({"a", "b", "c"}, "b", 1), QStringList({"a", "c", "b"}));
        QCOMPARE(moved({"a", "b"}, "a", -1), QStringList({"a", "b"}));
        QCOMPARE(moved({"a", "b"}, "other", 1), QStringList({"a", "b"}));
    }
    void aWindowFindsItsApp()
    {
        const QStringList ids = {"org.videolan.VLC", market, "steam"};
        const QHash<QString, QString> classes = {{"steamwebhelper", "steam"}};
        QCOMPARE(entryFor(market, ids, classes), market);
        QCOMPARE(entryFor("vlc", ids, classes), QString("org.videolan.VLC"));
        QCOMPARE(entryFor("SteamWebHelper", ids, classes), QString("steam"));
        QCOMPARE(entryFor("lc", ids, classes), QString());
        QCOMPARE(entryFor("", ids, classes), QString());
    }
    void homeIsShortOrHeldAndNeverBoth()
    {
        HomeButton b;
        b.down(0);
        QCOMPARE(b.still(499), HomeButton::Nothing);
        QCOMPARE(b.up(499), HomeButton::Pressed);
        b.down(1000);
        b.down(1100); // The key repeats.
        QCOMPARE(b.still(1500), HomeButton::Held);
        QCOMPARE(b.still(1600), HomeButton::Nothing);
        QCOMPARE(b.up(1700), HomeButton::Nothing);
        QCOMPARE(b.up(1800), HomeButton::Nothing);
        // Its controller was switched off by holding it. The next press counts from its start.
        b.down(2000);
        b.forget();
        QCOMPARE(b.still(9000), HomeButton::Nothing);
        b.down(9000);
        QCOMPARE(b.up(9100), HomeButton::Pressed);
    }
    void aNetworkAsksOnlyForWhatItNeeds()
    {
        QCOMPARE(joinBy({}), Join::Open);
        QCOMPARE(joinBy({.locked = true, .psk = true}), Join::Password);
        QCOMPARE(joinBy({.locked = true, .psk = true, .sae = true}), Join::Password);
        QCOMPARE(joinBy({.locked = true, .sae = true}), Join::NewPassword);
        QCOMPARE(joinBy({.locked = true, .owe = true}), Join::Encrypted);
        QCOMPARE(joinBy({.locked = true, .oweToo = true}), Join::Open);
        QCOMPARE(joinBy({.locked = true}), Join::Cannot);
    }
    void aBluetoothDeviceIsKnownByWhatItSays()
    {
        const QString keys = "00001812-0000-1000-8000-00805f9b34fb", sound = "0000110B-0000-1000-8000-00805F9B34FB";
        QCOMPARE(bluetoothKind("input-gaming", 0, {}), Kind::Controller);
        QCOMPARE(bluetoothKind("audio-headset", 0, {}), Kind::Sound);
        QCOMPARE(bluetoothKind("", 0, {sound}), Kind::Sound);
        QCOMPARE(bluetoothKind("phone", 0, {sound}), Kind::Other);
        QCOMPARE(bluetoothKind("", 0x0180, {}), Kind::Remote);
        QCOMPARE(bluetoothKind("", 0x0941, {}), Kind::Sound);
        QCOMPARE(bluetoothKind("input-keyboard", 0x03c1, {keys}), Kind::Keyboard);
        QCOMPARE(bluetoothKind("", 0, {keys}), Kind::Remote);
        QCOMPARE(bluetoothKind("", 0, {}), Kind::Other);
    }
    void theScreenSaysWhichSocketThisIs()
    {
        // Two pieces: the first says nothing here, the second has a block of 2 bytes and then HDMI's.
        QByteArray edid(256, 0);
        QCOMPARE(cec::socketIn(edid), cec::nowhere);
        edid.replace(128, 14, QByteArray::fromHex("02030e00" "42" "1004" "65" "030c00" "2100").leftJustified(14, 0));
        QCOMPARE(cec::socketIn(edid), 0x2100);
        QCOMPARE(cec::socketIn(edid.first(130)), cec::nowhere);
        // A list that says it is longer than it is must not be read past its end.
        edid[130] = char(0xff);
        edid.replace(132, 124, QByteArray(124, 0x7f));
        QCOMPARE(cec::socketIn(edid), cec::nowhere);
    }
    void theTvIsAnswered()
    {
        const auto hex = [](const char *text) { return QByteArray::fromHex(text); };
        cec::Talk talk;
        // Without a place yet, the TV can still be woken.
        QCOMPARE(talk.show(), (QList<cec::Message>{{0, hex("04")}}));
        QVERIFY(!talk.shown());
        talk.setPlace(0x2000);
        QCOMPARE(talk.show(), (QList<cec::Message>{{0, hex("04")}, {15, hex("822000")}}));
        QVERIFY(talk.shown());
        QCOMPARE(talk.hear(5, 15, hex("85"), 0).answers, (QList<cec::Message>{{15, hex("822000")}}));
        // Something else is shown, and the TV is left alone from then on.
        talk.hear(8, 15, hex("821000"), 0);
        QVERIFY(!talk.shown());
        QVERIFY(talk.hear(0, 15, hex("85"), 0).answers.isEmpty());
        QVERIFY(talk.leave().isEmpty());
        // Back to this one with the TV's remote, straight or through an amplifier.
        QCOMPARE(talk.hear(0, 15, hex("862000"), 0).answers, (QList<cec::Message>{{15, hex("822000")}}));
        talk.hear(0, 15, hex("8020001000"), 0);
        QVERIFY(!talk.shown());
        talk.hear(5, 15, hex("812000"), 0);
        QVERIFY(talk.shown());
        QCOMPARE(talk.leave(), (QList<cec::Message>{{0, hex("36")}}));
        QVERIFY(talk.leave().isEmpty());

        QCOMPARE(talk.hear(0, 4, hex("8f"), 0).answers, (QList<cec::Message>{{0, hex("9000")}}));
        QCOMPARE(talk.hear(0, 4, hex("8d00"), 0).answers, (QList<cec::Message>{{0, hex("8e00")}}));
        // What is not known is refused, but never when it was said to all, or a refusal itself.
        QCOMPARE(talk.hear(0, 4, hex("9f"), 0).answers, (QList<cec::Message>{{0, hex("009f00")}}));
        QVERIFY(talk.hear(0, 15, hex("9f"), 0).answers.isEmpty());
        QVERIFY(talk.hear(0, 4, hex("008d00"), 0).answers.isEmpty());
        QVERIFY(talk.hear(0, 4, hex("80"), 0).answers.isEmpty()); // Cut short.
        talk.hear(0, 4, hex("47") + "Living room", 0);
        QCOMPARE(talk.name(), QString("Living room"));
        QVERIFY(!talk.shown());
        talk.hear(0, 4, hex("4401"), 0); // Its remote is passed on, so it does show this device.
        QCOMPARE(talk.hear(5, 15, hex("36"), 0).did, cec::Did::Nothing);
        talk.setPlace(cec::nowhere); // The cable was pulled.
        QVERIFY(!talk.shown());
        talk.setPlace(0x2000);
        talk.show();
        const auto off = talk.hear(0, 15, hex("36"), 0);
        QVERIFY(off.did == cec::Did::TurnedOff && off.wasShown);
        QVERIFY(!talk.hear(0, 15, hex("36"), 0).wasShown);
    }
    void backHeldLeadsHome()
    {
        const QByteArray back = QByteArray::fromHex("440d"), up = QByteArray::fromHex("45");
        cec::Talk talk;
        int home = 0;
        for (int now = 0; now <= 3000; now += 300)
            home += talk.hear(0, 4, back, now).did == cec::Did::HeldBack;
        QCOMPARE(home, 1);
        // Pressed often is not held, also on a TV that does not say when it is let go.
        talk.hear(0, 4, up, 3000);
        for (int now = 4000; now < 8000; now += 250) {
            QCOMPARE(talk.hear(0, 4, back, now).did, cec::Did::Nothing);
            talk.hear(0, 4, up, now + 50);
        }
        for (int now = 10000; now < 16000; now += 700)
            QCOMPARE(talk.hear(0, 4, back, now).did, cec::Did::Nothing);
        QCOMPARE(talk.hear(0, 4, QByteArray::fromHex("4471"), 20000).did, cec::Did::AskedMenu);
        QCOMPARE(talk.hear(0, 4, QByteArray::fromHex("4471"), 20200).did, cec::Did::Nothing);
    }
    void controllersHaveTheirOwnButtons()
    {
        QCOMPARE(buttonsOf(0x045e, 0x0b12).ok, QStringLiteral("A"));
        QCOMPARE(buttonsOf(0x054c, 0x0ce6).ok, QStringLiteral("✕"));
        const auto switchPro = buttonsOf(0x057e, 0x2009), switch2Pro = buttonsOf(0x057e, 0x2069);
        QVERIFY(switchPro.okIsEast && switchPro.ok == QStringLiteral("A"));
        QVERIFY(!switch2Pro.okIsEast && switch2Pro.ok == QStringLiteral("A"));
        // Nobody knows what is on this one, so nothing is claimed.
        QVERIFY(buttonsOf(0x1234, 1).ok.isEmpty() && !buttonsOf(0x1234, 1).okIsEast);
    }
    void batteriesSayHowFullTheyAre()
    {
        QCOMPARE(batteryOf(QStringLiteral("85\n"), {}), 85);
        QCOMPARE(batteryOf({}, QStringLiteral("Low\n")), 20);
        QCOMPARE(batteryOf({}, QStringLiteral("Unknown\n")), -1);
        QCOMPARE(batteryOf({}, {}), -1);
    }
    void aBatteryIsNotAlwaysAControllers()
    {
        const auto kind = [](const char *id, const char *model) { return batteryKind(QString::fromLatin1(id), QString::fromLatin1(model)); };
        QCOMPARE(kind("ps-controller-battery-aa:bb", ""), Kind::Controller);
        QCOMPARE(kind("hid-aa:bb-battery", "8BitDo SN30 Pro"), Kind::Controller);
        QCOMPARE(kind("hid-aa:bb-battery", "Shield Remote"), Kind::Remote);
        QCOMPARE(kind("hidpp_battery_0", "Wireless Mouse M185"), Kind::Mouse);
        QCOMPARE(kind("hidpp_battery_1", "Wireless Keyboard K270"), Kind::Keyboard);
        QCOMPARE(kind("hidpp_battery_2", "ERGO M575"), Kind::Other);
    }
    void anAppIsKnownByItsUnit()
    {
        const QString user = QStringLiteral("0::/user.slice/user-1000.slice/user@1000.service/app.slice/");
        QCOMPARE(appOfUnit(user + QStringLiteral("app-org.kde.kcalc@0a1b.service\n")), QStringLiteral("org.kde.kcalc"));
        QCOMPARE(appOfUnit(user + QStringLiteral("app-flatpak-com.valvesoftware.Steam-1234.scope")), QStringLiteral("com.valvesoftware.Steam"));
        QCOMPARE(appOfUnit(user + QStringLiteral("app-KDE-my\\x2dgame-77.scope")), QStringLiteral("my-game"));
        QCOMPARE(appOfUnit(user + QStringLiteral("app-my\\x2dgame@1.service")), QStringLiteral("my-game"));
        QCOMPARE(appOfUnit(user + QStringLiteral("dbus-:1.2-org.kde.portal@0.service")), QString());
        QCOMPARE(appOfUnit(QStringLiteral("0::/user.slice/user-1000.slice/session-2.scope")), QString());
        QCOMPARE(appOfUnit({}), QString());
        QVERIFY(mayShow(QStringLiteral("a"), {}, {QStringLiteral("a")}));
        QVERIFY(mayShow({}, QStringLiteral("a"), {QStringLiteral("a")}));
        QVERIFY(!mayShow({}, {}, {QStringLiteral("a")}));
    }
    void aChildIsWarnedOnceEach()
    {
        int warned = 0;
        QList<int> said;
        for (int left = 1200; left >= 0; left -= 10)
            if (const int minutes = warnAt(left, warned))
                said << minutes;
        QCOMPARE(said, (QList<int>{10, 5, 1}));
        QCOMPARE(warnAt(900, warned), 0); // More time was given, and it starts again.
        QCOMPARE(warnAt(600, warned), 10);
        warned = 0;
        QCOMPARE(warnAt(50, warned), 1); // Not all three at once.
        QCOMPARE(warnAt(40, warned), 0);
        QCOMPARE(warnAt(-1, warned), 0);
    }
    void volumeStaysInItsRange()
    {
        QCOMPARE(volumeStep(98, 5), 100);
        QCOMPARE(volumeStep(3, -5), 0);
    }
};
QTEST_GUILESS_MAIN(DecideTest)
#include "decide.moc"
