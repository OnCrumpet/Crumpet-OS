#include "../src/aloud.h"
#include "../src/cec.h"
#include "../src/decide.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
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
    void whatIsAddedIsTheNameOfAnApp()
    {
        QCOMPARE(addingOf("net.hhoney.rota").last(), "net.hhoney.rota");
        QVERIFY(addingOf("org.gnome.Four-in-a-row").contains("flathub"));
        for (const char *no : {"", "rota", "net.rota", "--user", "-y.a.b", "net.hhoney.rota extra", "net.hhoney.rota\n", "net..rota", "net/hhoney.rota.x", "https://a.b.c"})
            QVERIFY2(addingOf(no).isEmpty(), no);
    }
    void onlyTheBrowserHasOneWindowForAll()
    {
        const QString site = QStringLiteral("crumpet-web-youtube-com"), photos = QStringLiteral("io.github.oncrumpet.photos");
        QVERIFY(takesWindowOf(site, browser) && takesWindowOf(browser, site) && takesWindowOf(browser, browser));
        QVERIFY(!takesWindowOf(photos, browser) && !takesWindowOf(site, photos) && !takesWindowOf(photos, photos));
        QVERIFY(!takesWindowOf(browser, QString())); // Nothing is small.
    }
    void howMuchOfItIsHere()
    {
        // As Flatpak 1.18.6 said it into a pipe.
        QCOMPARE(howFar(QStringLiteral("Installing…                        0%  0 bytes/s\n")), 0);
        QCOMPARE(howFar(QStringLiteral("Installing… ██████████▍           52%\n")), 52);
        QCOMPARE(howFar(QStringLiteral("Installing… ████████████████████ 100%\n")), 100);
        QCOMPARE(howFar(QStringLiteral("Installing 1/4… ██████████           50%  2.3 MB/s\n")), 12);
        QCOMPARE(howFar(QStringLiteral("Installing 4/4… ████████████████████ 100%\n")), 100);
        for (const char *no : {"", "Installing…", "Installing 2/3…", "Installation complete.", " 1.\t \torg.gottcode.CuteMaze\tstable\ti\tflathub\t< 466.4 kB", "Installing 5/4… 10%", "Installing 0/0… 10%", "Installing… 101%"})
            QVERIFY2(howFar(QString::fromUtf8(no)) == -1, no);
    }
    void aChildsGameCanGoOnceItIsNotTheirs()
    {
        const QString rota = "net.hhoney.rota", there = "/var/lib/flatpak/exports/share/applications/net.hhoney.rota.desktop";
        QVERIFY(mayLeave(rota, there, {"org.gottcode.CuteMaze"}));
        QVERIFY(!mayLeave(rota, there, {rota}));
        QVERIFY(!mayLeave("org.videolan.VLC", "/var/lib/flatpak/exports/share/applications/org.videolan.VLC.desktop", {}));
        QVERIFY(!mayLeave(rota, "/usr/share/applications/net.hhoney.rota.desktop", {}));
    }
    void eachChildHasAPlayerOfTheirOwn()
    {
        const QString kart = "net.supertuxkart.SuperTuxKart", there = "/var/lib/flatpak/exports/share/applications/net.supertuxkart.SuperTuxKart.desktop";
        QVERIFY(keepsOneForEach(kart, there));
        QVERIFY(!keepsOneForEach(kart, "/var/home/crumpet/.local/share/flatpak/exports/share/applications/net.supertuxkart.SuperTuxKart.desktop"));
        QVERIFY(!keepsOneForEach("com.valvesoftware.Steam", there));
        // Nor one answer for all on what a parent chose there by age.
        QVERIFY(keepsOneForEach("io.github.oncrumpet.home.only.youtubekids", "/usr/share/applications/io.github.oncrumpet.home.only.youtubekids.desktop"));
        QVERIFY(isChild("c1") && isChild("c12"));
        for (const char *no : {"", "c", "grown", "..", "c1/..", "c1\n", "/c1", "C1"})
            QVERIFY2(!isChild(no), no);
    }
    void aWebsiteForChildrenIsNotTheBrowser()
    {
        const QString site = "io.github.oncrumpet.home.only.youtubekids", entry = "/usr/share/applications/" + site + ".desktop", browser = "io.github.oncrumpet.browser";
        QVERIFY(isOnlySite(site, entry));
        // Only ours open nothing else. Somebody can write an entry with such a name.
        QVERIFY(!isOnlySite(site, "/var/home/crumpet/.local/share/applications/" + site + ".desktop"));
        QVERIFY(!isOnlySite(browser, "/usr/share/applications/io.github.oncrumpet.browser.desktop"));
        QCOMPARE(placeOf({site, entry, true, false}, {}, {}), Place::Nowhere);
        QCOMPARE(removalOf(site, entry, {}, {"/usr/lib/crumpet-home/one-site"}), QStringList());
        // Its window has the browser's name, and would be refused.
        const auto command = [](const QByteArray &folder) { return QByteArrayList{"/usr/bin/crumpet-browser", "--user-data-dir=" + folder, "--app=youtubekids", {}}.join('\0'); };
        const QByteArray theirs = command("/var/home/crumpet/.local/share/crumpet-children/c2/.config/crumpet-only-youtubekids");
        QCOMPARE(siteOf(browser, theirs, {browser, site}), site);
        // As the browser leaves it once it runs.
        QCOMPARE(siteOf(browser, QByteArray(theirs).replace('\0', ' ').trimmed() + '\0', {browser, site}), site);
        QCOMPARE(siteOf(browser, theirs, {browser}), browser);
        QCOMPARE(siteOf(browser, command("/var/home/crumpet/.config/crumpet-browser"), {browser, site}), browser);
        QCOMPARE(siteOf(browser, QByteArrayList({"/usr/bin/crumpet-browser", "https://example.org/crumpet-only-youtubekids"}).join('\0'), {browser, site}), browser);
        QCOMPARE(siteOf(browser, {}, {browser, site}), browser);
        // Another program that is told of that folder is still that one.
        QCOMPARE(siteOf("org.kde.konsole", theirs, {browser, site}), QString("org.kde.konsole"));
        QCOMPARE(siteOf({}, theirs, {browser, site}), QString());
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
        qputenv("PATH", path);
    }
    void whatCameWithTheSystemIsATool()
    {
        const auto place = [](const App &app, QStringList home = {}, QStringList removed = {}) { return placeOf(app, home, removed); };
        QCOMPARE(place({"assistant", "/usr/share/applications/assistant.desktop"}), Place::Tool);
        QCOMPARE(place({market, "/usr/share/applications/m.desktop"}), Place::Home);
        QCOMPARE(place({"io.github.oncrumpet.photos", "/usr/share/applications/p.desktop"}), Place::Home);
        QCOMPARE(place({"io.github.oncrumpet.live", "/usr/share/applications/l.desktop"}), Place::Home);
        QCOMPARE(place({"io.github.oncrumpet.files", "/usr/share/applications/f.desktop"}), Place::Home);
        QCOMPARE(place({"io.github.oncrumpet.films", "/usr/share/applications/i.desktop"}), Place::Home);
        QCOMPARE(place({"io.github.oncrumpet.radio", "/usr/share/applications/r.desktop"}), Place::Home);
        QCOMPARE(place({"io.github.oncrumpet.movein", "/usr/share/applications/m.desktop"}), Place::Home);
        QCOMPARE(place({"org.example.Films", "/var/lib/flatpak/exports/share/applications/f.desktop"}), Place::Home);
        QCOMPARE(place({"org.example.Films", "/var/lib/flatpak/f.desktop"}, {}, {"org.example.Films"}), Place::Other);
        // Someone who wants a tool on the home row may have it there.
        QCOMPARE(place({"assistant", "/usr/share/applications/assistant.desktop"}, {"assistant"}), Place::Home);
        QCOMPARE(place({"secret", "/var/x", true}), Place::Nowhere);
        QCOMPARE(place({"io.github.oncrumpet.home.try", "/usr/share/x"}), Place::Nowhere);
        QCOMPARE(place({"htop", "/var/x", false, true}), Place::Tool);
        // One tile for a package that has many, unless somebody wants more.
        const QString office = "org.libreoffice.LibreOffice", writer = office + ".writer";
        const QString exported = "/var/lib/flatpak/exports/share/applications/x.desktop";
        QVERIFY(isPart(writer, exported, office));
        QVERIFY(isPart(writer, "/home/crumpet/.local/share/flatpak/exports/share/applications/x.desktop", office));
        QVERIFY(!isPart(office, exported, office));
        QVERIFY(!isPart(office + "Extra", exported, office));
        QVERIFY(!isPart(".hidden", exported, {}));
        QVERIFY(!isPart("org.chromium.Chromium.a-site", "/home/crumpet/.local/share/applications/x.desktop", "org.chromium.Chromium"));
        QCOMPARE(place({writer, "/var/x", false, false, true}), Place::Other);
        QCOMPARE(place({writer, "/var/x", false, false, true}, {writer}), Place::Home);
    }
    void whatPeopleAddedCanBeTakenOff()
    {
        const auto of = [](const char *id, const char *path, const char *flatpak = "", QStringList exec = {}) {
            return removalOf(QString::fromLatin1(id), QString::fromLatin1(path), QString::fromLatin1(flatpak), exec).join(QLatin1Char(' '));
        };
        const QString uninstall = QStringLiteral("flatpak uninstall --noninteractive --assumeyes ");
        QCOMPARE(of("org.videolan.VLC", "/var/lib/flatpak/exports/share/applications/org.videolan.VLC.desktop", "org.videolan.VLC"), uninstall + QStringLiteral("--system org.videolan.VLC"));
        QCOMPARE(of("org.videolan.VLC", "/home/crumpet/.local/share/flatpak/exports/share/applications/org.videolan.VLC.desktop"), uninstall + QStringLiteral("--user org.videolan.VLC"));
        // Some bring several entries.
        QCOMPARE(of("org.libreoffice.LibreOffice.writer", "/var/lib/flatpak/exports/share/applications/a.desktop", "org.libreoffice.LibreOffice"), uninstall + QStringLiteral("--system org.libreoffice.LibreOffice"));
        // What came with the system, what everything else comes from, and what flatpak would take for an option.
        QCOMPARE(of("org.kde.konsole", "/usr/share/applications/org.kde.konsole.desktop"), QString());
        QCOMPARE(of("io.github.oncrumpet.market", "/var/lib/flatpak/exports/share/applications/io.github.oncrumpet.market.desktop"), QString());
        QCOMPARE(of("io.github.oncrumpet.browser", "/var/lib/flatpak/exports/share/applications/io.github.oncrumpet.browser.desktop"), QString());
        QCOMPARE(of("a", "/var/lib/flatpak/exports/share/applications/a.desktop", "--all"), QString());
        // Websites belong to the browser. Without its own word for which one, nothing is started.
        const char *site = "io.github.oncrumpet.browser.app-netflix-1", *there = "/home/crumpet/.local/share/applications/io.github.oncrumpet.browser.app-netflix-1.desktop";
        QCOMPARE(of(site, there, "", {QStringLiteral("/opt/browser"), QStringLiteral("--tv"), QStringLiteral("--app=netflix-1")}), QStringLiteral("/opt/browser --tv --remove-app=netflix-1"));
        QCOMPARE(of(site, there, "", {QStringLiteral("/opt/browser"), QStringLiteral("--app=netflix-12")}), QString());
        // Those that Crumpet Market wrote are only an entry, among the person's own.
        const QStringList opens{QStringLiteral("/opt/browser"), QStringLiteral("--url=https://www.youtube.com/tv")};
        QCOMPARE(of("crumpet-web-youtube-com", "/home/crumpet/.local/share/applications/crumpet-web-youtube-com.desktop", "", opens), QStringLiteral("rm -- /home/crumpet/.local/share/applications/crumpet-web-youtube-com.desktop"));
        QCOMPARE(of("crumpet-web-youtube-com", "/usr/share/applications/crumpet-web-youtube-com.desktop", "", opens), QString());
        QCOMPARE(of("crumpet-web-youtube-com", "/home/crumpet/.local/share/applications/other.desktop", "", opens), QString());
        QCOMPARE(of("crumpet-web-youtube-com", "/home/crumpet/.local/share/applications/crumpet-web-youtube-com.desktop", "", {QStringLiteral("/opt/browser")}), QString());
        QVERIFY(isWebApp(QStringLiteral("crumpet-web-youtube-com")) && isWebApp(QString::fromLatin1(site)) && !isWebApp(QStringLiteral("crumpet-files")));
        QVERIFY(opensOurBrowser({"/usr/bin/crumpet-browser", "--url=https://example.org"}) && opensOurBrowser({"flatpak", "run", "io.github.oncrumpet.browser", "--app=x"}));
        QVERIFY(!opensOurBrowser({"firefox", "--url=https://example.org/crumpet-browser-news"}));
        QVERIFY(!opensOurBrowser({"firefox", "https://example.org/crumpet-browser"}));
        QCOMPARE(startedBy({"/usr/bin/flatpak", "run", "--branch=stable", "tv.kodi.Kodi", "--fs"}), QStringLiteral("tv.kodi.Kodi"));
        QCOMPARE(startedBy({"/usr/lib/crumpet-browser/crumpet-browser", "--url=https://example.org"}), QStringLiteral("io.github.oncrumpet.browser"));
        QVERIFY(startedBy({"/usr/lib/crumpet-browser/crumpet-browser", "--type=renderer"}).isEmpty() && startedBy({"flatpak", "install", "tv.kodi.Kodi"}).isEmpty());
        QVERIFY(startedBy({}).isEmpty() && startedBy({"flatpak", "run"}).isEmpty() && startedBy({"sh", "run", "tv.kodi.Kodi"}).isEmpty());
        QCOMPARE(of(site, there, "", {QStringLiteral("--app=netflix-1")}), QString());
        const QStringList steam{"/usr/bin/steam", "%U"}, boxed{"/usr/bin/flatpak", "run", "--command=start", "org.example.Launcher", "@@u", "%U", "@@"};
        QVERIFY(startOneProgram(steam, {"steam", "steam://rungameid/620"}) && startOneProgram({"env", "LANG=de", "steam", "steam://rungameid/620"}, steam));
        QVERIFY(startOneProgram(boxed, {"flatpak", "run", "org.example.Launcher", "launcher://game"}));
        QVERIFY(!startOneProgram(boxed, {"flatpak", "run", "tv.kodi.Kodi"}) && !startOneProgram(steam, {"kodi", "steam://a"}) && !startOneProgram(boxed, steam));
        QVERIFY(!startOneProgram({"xdg-open", "steam://a"}, {"xdg-open", "steam://b"}) && !startOneProgram({"flatpak", "run", "org.example.Launcher", "launcher://a"}, {"flatpak", "run", "org.example.Launcher", "launcher://b"}));
        // A window without a name of its own, in the unit of the first game: it may be the second one.
        QVERIFY(mayBeFrom({"steam", "steam://b"}, {}, {"steam", "steam://a"}) && !mayBeFrom({"steam", "steam://b"}, "a", {"steam", "steam://a"}));
        QVERIFY(mayBeFrom({"flatpak", "run", "org.example.Launcher", "launcher://b"}, {}, {"flatpak", "run", "org.example.Launcher", "launcher://a"}));
        QVERIFY(!mayBeFrom({"kodi"}, {}, {"steam", "steam://a"}) && !mayBeFrom({"xdg-open", "steam://b"}, {}, {"xdg-open", "steam://a"}) && !mayBeFrom({}, {}, {}));
        QVERIFY(!startOneProgram({"wine", "/a.exe"}, {"wine", "/b.exe"}) && !startOneProgram({"flatpak", "install"}, {"flatpak", "install"}) && !startOneProgram({}, {}));
    }
    void theRowKeepsItsOrder()
    {
        QCOMPARE(arrange({}, {"films", browser, market}, {}, true), QStringList({market, browser, "films"}));
        QCOMPARE(arrange({"films", market, "gone", "films"}, {"new", "films", market, browser}, {browser}, true), QStringList({"films", market, "new"}));
        const QString help = "io.github.oncrumpet.help";
        QCOMPARE(arrange({}, {help, "films", browser, "game", market}, {}, true), QStringList({market, browser, "films", "game", help}));
        // Of ours, what most people come for stands before the rest.
        const QString ours = "io.github.oncrumpet.";
        QCOMPARE(arrange({}, {ours + "backup", ours + "cast", ours + "radio", help, ours + "films", browser, market}, {}, true),
                 QStringList({market, browser, ours + "cast", ours + "films", ours + "radio", help, ours + "backup"}));
        // What children wished for does not push the grown-ups' own aside.
        const QString maze = "org.gottcode.CuteMaze";
        QCOMPARE(arrange({}, {maze, help, "films", market}, {}, true), QStringList({market, "films", help, maze}));
        QFile games(QStringLiteral(HOME_DIR "/ui/Games.qml"));
        QVERIFY(games.open(QIODevice::ReadOnly));
        static const QRegularExpression ids(QStringLiteral("\\{ id: \"((?!io[.]github[.]oncrumpet)[^\"]+)\""));
        int found = 0;
        for (const auto &match : ids.globalMatch(QString::fromUtf8(games.readAll()))) {
            ++found;
            QVERIFY2(isWishedFor(match.captured(1)), qPrintable(match.captured(1)));
        }
        QVERIFY(found >= 5);
        // On a phone, whose dock shows the first four.
        QCOMPARE(arrange({}, {help, "films", browser, "game", market}, {}, false), QStringList({market, browser, help, "films", "game"}));
    }
    void whatIsAddedLaterStandsBehind()
    {
        QCOMPARE(asTheyCame({}, {"a", market, "b"}), QStringList({"a", "b"}));
        QCOMPARE(asTheyCame({"kodi", "gone"}, {"a", browser, "kodi"}), QStringList({"kodi", "gone", "a"}));
        QCOMPARE(asTheyCame({"kodi"}, {}), QStringList({"kodi"}));
    }
    void whatATunerIsForComesFirst()
    {
        const QString live = "io.github.oncrumpet.live", photos = "io.github.oncrumpet.photos";
        const QStringList all = {live, photos, "films", browser, market};
        QCOMPARE(arrange({}, all, {}, true), QStringList({market, browser, "films", photos, live}));
        QCOMPARE(arrange({}, all, {}, true, live), QStringList({market, browser, live, "films", photos}));
        QCOMPARE(arrange({}, {live, photos}, {}, true, live), QStringList({live, photos}));
        QCOMPARE(arrange({"films", market, browser}, all, {}, true, live), QStringList({"films", market, live, browser, photos}));
        // Where somebody put it, it stays, and what was taken off does not come back.
        QCOMPARE(arrange({market, "films", live, browser}, all, {}, true, live), QStringList({market, "films", live, browser, photos}));
        QCOMPARE(arrange({}, all, {live}, true, live), QStringList({market, browser, "films", photos}));
        QCOMPARE(arrange({}, {photos, market}, {}, true, live), QStringList({market, photos}));
    }
    void theWayOutIsSaidThreeTimes()
    {
        QVERIFY(tellsTheWay("game", {}));
        QVERIFY(tellsTheWay("game", {"films", "cards"}));
        QVERIFY(!tellsTheWay("game", {"films", "game"}));
        QVERIFY(!tellsTheWay("game", {"films", "cards", "radio"}));
        QVERIFY(!tellsTheWay(browser, {}));
        QVERIFY(!tellsTheWay({}, {}));
    }
    void someAppsAreNotForChildren()
    {
        const QString photos = "io.github.oncrumpet.photos";
        QCOMPARE(forChildren({photos, market, "io.github.oncrumpet.files", "films", "org.kde.konsole", "io.github.oncrumpet.movein", "io.github.oncrumpet.cast", "io.github.oncrumpet.remote", "io.github.oncrumpet.backup", "io.github.oncrumpet.films"}), QStringList({photos, "films"}));
    }
    void aChildStartsWhatWasGiven()
    {
        // Market is offered to no child, whatever the list says. Casting never comes from the list.
        const QStringList given{"films", market, casting}, offered{"films", "chess"};
        QVERIFY(mayStart("films", given, offered, false));
        QVERIFY(!mayStart("chess", given, offered, true));
        QVERIFY(!mayStart(market, given, offered, true));
        QVERIFY(!mayStart(casting, given, offered, false));
        QVERIFY(mayStart(casting, {}, offered, true));
    }
    void musicStaysBehind()
    {
        QCOMPARE(musicLevel(0), 0.f);
        QCOMPARE(musicLevel(50), 1.f);
        QVERIFY(musicLevel(5) < 0.08f);
        QVERIFY(qAbs(musicLevel(100) - 3.162f) < 0.001f);
        for (int percent = 1; percent <= 100; ++percent)
            QVERIFY(musicLevel(percent) > musicLevel(percent - 1));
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
        // One that is just being removed is not seen.
        QCOMPARE(moved({"a", "x", "y", "b"}, "a", 1, {"x", "y"}), QStringList({"x", "y", "b", "a"}));
        QCOMPARE(moved({"x", "a"}, "a", -1, {"x"}), QStringList({"x", "a"}));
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
        // What the games themselves say, seen with xprop.
        const QStringList games = {"net.sourceforge.ExtremeTuxRacer", "net.hhoney.rota", "org.gottcode.CuteMaze"};
        const auto scope = [](const QString &app) { return QStringLiteral("0::/user.slice/user-1000.slice/user@1000.service/app.slice/app-flatpak-%1-412.scope\n").arg(app); };
        QCOMPARE(entryOf("Extreme Tux Racer 0.8.4", scope(games[0]), games, {}), games[0]);
        QCOMPARE(entryOf("ROTA: Bend Gravity", scope(games[1]), games, {}), games[1]);
        QCOMPARE(entryOf("cutemaze", scope(games[1]), games, {}), games[2]);
        QCOMPARE(entryOf("Something", scope("org.other.app"), games, {}), QString());
        QCOMPARE(entryOf("ROTA: Bend Gravity", scope(games[1]), {}, {}), QString());
        // A game that Crumpet Market started, and Market's tile has to go on opening Market.
        const QString market = "io.github.oncrumpet.market";
        QCOMPARE(entryOf("Something", scope(market), {market}, {}), QString());
        QCOMPARE(entryOf("Something", "0::/user.slice/session-2.scope\n", games, {}), QString());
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
    void okIsTheButtonOfAMouse()
    {
        Grip g;
        // A click.
        QCOMPARE(g.down(0), Grip::Press);
        QCOMPARE(g.down(50), Grip::Nothing);
        QCOMPARE(g.up(100), Grip::Release);
        QCOMPARE(g.up(110), Grip::Nothing);
        // Held while it moves: it draws until it is let go.
        QCOMPARE(g.down(1000), Grip::Press);
        g.moved();
        QCOMPARE(g.up(5000), Grip::Release);
        QVERIFY(!g.stays());
        // Held alone: it stays down, whatever moves, until the next press, which does nothing else.
        QCOMPARE(g.down(6000), Grip::Press);
        QCOMPARE(g.up(6000 + Grip::staysAfter), Grip::Stays);
        g.moved();
        QVERIFY(g.stays());
        QCOMPARE(g.down(9000), Grip::Release);
        QCOMPARE(g.up(9900), Grip::Nothing);
        QVERIFY(!g.stays());
        QCOMPARE(g.letGo(), Grip::Nothing);
        // The quick menu comes, or a PIN is asked for: nothing may stay down under it.
        QCOMPARE(g.down(10000), Grip::Press);
        QCOMPARE(g.letGo(), Grip::Release);
        QCOMPARE(g.up(10100), Grip::Nothing);
        g.down(11000);
        g.up(12000);
        QVERIFY(g.stays());
        QCOMPARE(g.letGo(), Grip::Release);
        QVERIFY(!g.stays());
    }
    void aLoadingAppStaysBehind()
    {
        const auto app = QStringLiteral("org.example.Stars"), other = QStringLiteral("org.example.Paint");
        QVERIFY(staysBehind({true, false, 5000, app, {}}));
        QVERIFY(staysBehind({true, false, 5000, app, other})); // Another one is awaited.
        QVERIFY(!staysBehind({false, false, 5000, app, {}})); // Files or Market may have led to it.
        QVERIFY(!staysBehind({true, true, 5000, app, {}}));
        QVERIFY(!staysBehind({true, false, -1, app, {}}));
        QVERIFY(!staysBehind({true, false, 180000, app, {}}));
        QVERIFY(!staysBehind({true, false, 5000, app, app})); // Started once more.
        QVERIFY(!staysBehind({true, false, 5000, {}, other})); // It can be the awaited one.
        const auto browser = QStringLiteral("io.github.oncrumpet.browser");
        QVERIFY(!staysBehind({true, false, 5000, browser, browser + QStringLiteral(".app-film")}));
    }
    void aRemovedAppCloses()
    {
        const QString app = QStringLiteral("org.example.Paint"), browser = QStringLiteral("io.github.oncrumpet.browser"), web = browser + QStringLiteral(".app-news"), name = QStringLiteral("News");
        QVERIFY(closesWith(app, {}, false, {app, {}, {}, {}, false}));
        QVERIFY(closesWith(app, {}, false, {{}, app, {}, {}, false})); // Known only by its unit.
        QVERIFY(!closesWith(app, {}, false, {QStringLiteral("org.example.Other"), {}, {}, {}, false}));
        QVERIFY(!closesWith(app, {}, false, {app, {}, {}, {}, true})); // Somebody uses it.
        QVERIFY(closesWith(app, {}, true, {app, {}, {}, {}, true}));
        QVERIFY(!closesWith(QStringLiteral("crumpet-web-news"), name, true, {browser, {}, name, {}, false}));
        QVERIFY(closesWith(web, name, false, {browser, {}, name, {}, false}));
        QVERIFY(closesWith(web, name, false, {browser, {}, browser, name, false})); // It has just lost its name.
        QVERIFY(!closesWith(web, name, false, {browser, {}, QStringLiteral("Mail"), {}, false}));
        QVERIFY(!closesWith(web, name, false, {browser, {}, name, {}, true}));
        QVERIFY(!closesWith(web, name, true, {app, {}, name, {}, false}));
        QVERIFY(!closesWith(web, {}, true, {browser, {}, {}, {}, false}));
        QVERIFY(wasCalled(QStringLiteral("org.example.Old.desktop;org.example.Paint.desktop;"), app));
        QVERIFY(!wasCalled(QStringLiteral("org.example.Paint2.desktop;"), app) && !wasCalled({}, app));
    }
    void anotherBrowserOpensEveryWebsite()
    {
        const QStringList web{QStringLiteral("Network"), QStringLiteral("WebBrowser")};
        QVERIFY(isAnotherBrowser(QStringLiteral("org.mozilla.firefox"), web));
        QVERIFY(!isAnotherBrowser(QStringLiteral("org.gnome.Maps"), {QStringLiteral("Network")}));
        QVERIFY(!isAnotherBrowser(QStringLiteral("io.github.oncrumpet.browser"), web)); // It has a lock.
        QVERIFY(!isAnotherBrowser(QStringLiteral("crumpet-web-abc"), web)); // Told apart by what it starts.
    }
    void someAppsKnowBack()
    {
        QVERIFY(knowsBack({QStringLiteral("Network"), QStringLiteral("WebBrowser")}));
        QVERIFY(knowsBack({QStringLiteral("FileManager")}));
        QVERIFY(!knowsBack({QStringLiteral("Game"), QStringLiteral("CardGame")}));
        QVERIFY(!knowsBack({}));
    }
    void thePointerStartsSlowly()
    {
        QVERIFY(pointerSpeed(100) * 1080 * 0.1 < 20); // a short press
        QVERIFY(pointerSpeed(0) * 1080 * 0.1 > 5); // and yet it is seen to move
        QVERIFY(pointerSpeed(1200) > 0.6);
        QCOMPARE(pointerSpeed(1200), pointerSpeed(60000));
    }
    void aPressLeapsAndATurnAims()
    {
        struct Seen : Hand::Mouse {
            QPointF at;
            void move(QPointF by) override { at += by; }
            void button(bool) override {}
            void back(bool) override {}
        } seen;
        Hand hand(seen);
        qint64 now = 1000;
        const auto press = [&](Hand::Key key) {
            seen.at = {};
            hand.key(key, true, now);
            hand.step(now += 50);
            const double soon = std::abs(seen.at.x()) + std::abs(seen.at.y());
            if (soon > 0.0601) // It glides there, so that the eye can follow.
                return QPointF();
            hand.key(key, false, now);
            // It gets there also when the key is up already.
            for (int i = 0; hand.moves() && i < 100; ++i)
                hand.step(now += 16);
            now += 2000; // Slow hands count too.
            return seen.at;
        };
        const auto near = [](double one, double other) { return std::abs(one - other) < 0.0001; };
        QVERIFY(near(press(Hand::Right).x(), 0.12));
        QVERIFY(near(press(Hand::Right).x(), 0.12));
        // Back, and each turn halves it.
        QVERIFY(near(press(Hand::Left).x(), -0.06));
        QVERIFY(near(press(Hand::Right).x(), 0.03));
        // Up and down is another matter.
        // A list has lines of 0.05 to 0.06, and one press leads to the next. Many lead far.
        for (int i = 0; i < 4; ++i)
            QVERIFY(near(press(Hand::Down).y(), 0.06));
        QVERIFY(near(press(Hand::Down).y(), 0.12));
        QVERIFY(near(press(Hand::Down).y(), 0.12));
        QVERIFY(near(press(Hand::Up).y(), -0.06));
        QVERIFY(near(press(Hand::Down).y(), 0.03));
        // After a click it is a line again, whether it went far or turned before.
        const auto click = [&] { hand.key(Hand::Ok, true, now); hand.key(Hand::Ok, false, now += 100); };
        click();
        for (int i = 0; i < 4; ++i)
            QVERIFY(near(press(Hand::Down).y(), 0.06));
        QVERIFY(near(press(Hand::Down).y(), 0.12));
        click();
        QVERIFY(near(press(Hand::Down).y(), 0.06));
        hand.letGo(); // Another window comes.
        QVERIFY(near(press(Hand::Down).y(), 0.06));
        QVERIFY(near(press(Hand::Right).x(), 0.12));
        press(Hand::Left);
        press(Hand::Right);
        QVERIFY(near(press(Hand::Right).x(), 0.03));
        // Going on the same way it gets large again, and no larger than at first.
        QVERIFY(near(press(Hand::Right).x(), 0.06));
        QVERIFY(near(press(Hand::Right).x(), 0.12));
        QVERIFY(near(press(Hand::Right).x(), 0.12));
        // Never so small that it seems to stand still.
        for (int i = 0; i < 10; ++i)
            press(i % 2 ? Hand::Right : Hand::Left);
        QVERIFY(std::abs(press(Hand::Left).x()) * 1080 > 8);
        // After a click the next thing may be right beside it or far away.
        hand.key(Hand::Ok, true, now);
        hand.key(Hand::Ok, false, now + 100);
        QVERIFY(near(press(Hand::Left).x(), -0.03));
        QVERIFY(near(press(Hand::Left).x(), -0.03));
        QVERIFY(near(press(Hand::Left).x(), -0.06));
        QVERIFY(near(press(Hand::Left).x(), -0.12));
        // Held, it goes on by itself, and faster.
        seen.at = {};
        hand.key(Hand::Right, true, now);
        hand.step(now += 300);
        QVERIFY(near(seen.at.x(), 0.06)); // That was a turn.
        for (int i = 0; i < 100; ++i)
            hand.step(now += 16);
        QVERIFY(seen.at.x() > 0.4);
        hand.key(Hand::Right, false, now);
        QVERIFY(!hand.moves());
    }
    void aClickMeetsWhereThePressLeads()
    {
        struct Seen : Hand::Mouse {
            double at = 0, clicked = -1;
            void move(QPointF by) override { at += by.x(); }
            void button(bool down) override { clicked = down ? at : clicked; }
            void back(bool) override {}
        } seen;
        Hand hand(seen);
        hand.key(Hand::Right, true, 1000);
        hand.key(Hand::Right, false, 1010);
        hand.key(Hand::Ok, true, 1020);
        QVERIFY(std::abs(seen.clicked - 0.12) < 0.0001);
        // A remote that sends a held key as many presses does not run on for long after them.
        for (int i = 0; i < 40; ++i) {
            hand.key(Hand::Right, true, 1100 + i);
            hand.key(Hand::Right, false, 1100 + i);
        }
        hand.step(1400);
        QVERIFY(!hand.moves());
        // Nothing of a press is left for the next app.
        hand.key(Hand::Ok, false, 1100);
        hand.key(Hand::Right, true, 1200);
        hand.letGo();
        QVERIFY(!hand.moves());
    }
    void nothingStaysHeldInAnApp()
    {
        struct Seen : Hand::Mouse {
            QPointF at;
            QList<int> did; // 1 and -1 the button, 2 and -2 Back
            void move(QPointF by) override { at += by; }
            void button(bool down) override { did << (down ? 1 : -1); }
            void back(bool down) override { did << (down ? 2 : -2); }
        } seen;
        Hand hand(seen);
        // The shortest press moves it, and two arrows move it at a slant.
        hand.key(Hand::Right, true, 1000);
        hand.key(Hand::Right, false, 1005);
        hand.step(1200);
        QVERIFY(seen.at.x() > 0);
        QVERIFY(!hand.moves());
        seen.at = {};
        hand.key(Hand::Left, true, 2000);
        hand.key(Hand::Down, true, 2000);
        hand.step(2500);
        QVERIFY(seen.at.x() < 0 && seen.at.y() > 0);
        // The quick menu comes, or the controller is empty: a line, the button and Back all end.
        hand.key(Hand::Ok, true, 2500);
        hand.key(Hand::Back, true, 2500);
        QCOMPARE(seen.did, (QList{1, 2}));
        hand.letGo();
        QCOMPARE(seen.did, (QList{1, 2, -1, -2}));
        QVERIFY(!hand.moves());
        // What comes up only then is no second time, and the other way starts at once.
        seen.at = {};
        hand.key(Hand::Back, false, 2600);
        hand.key(Hand::Ok, false, 2600);
        hand.key(Hand::Left, false, 2600);
        hand.key(Hand::Right, true, 2700);
        hand.step(2750);
        QVERIFY(seen.at.x() > 0);
        QCOMPARE(seen.did.size(), 4);
        // A button that stays down ends too, and the next press clicks.
        hand.key(Hand::Right, false, 2800);
        hand.key(Hand::Ok, true, 3000);
        hand.key(Hand::Ok, false, 4000);
        QVERIFY(hand.stays());
        hand.letGo();
        QVERIFY(!hand.stays());
        hand.key(Hand::Ok, true, 5000);
        hand.key(Hand::Ok, false, 5100);
        QCOMPARE(seen.did, (QList{1, 2, -1, -2, 1, -1, 1, -1}));
        // Held while it moves, OK draws and lets go by itself.
        hand.key(Hand::Ok, true, 6000);
        hand.key(Hand::Up, true, 6100);
        hand.key(Hand::Ok, false, 7000);
        QVERIFY(!hand.stays());
    }
    void onlyWhatNeedsAMouseGetsAPointer()
    {
        QVERIFY(onlyKnowsMouse(QStringLiteral("org.tuxpaint.Tuxpaint")));
        QVERIFY(!onlyKnowsMouse(QStringLiteral("io.github.oncrumpet.browser")));
        QVERIFY(!onlyKnowsMouse(QString()));
        QVERIFY(madeForDesk(QStringLiteral("org.libreoffice.LibreOffice.writer"), {QStringLiteral("Office"), QStringLiteral("WordProcessor")}));
        QVERIFY(madeForDesk(QStringLiteral("org.mozilla.firefox"), {QStringLiteral("Network"), QStringLiteral("WebBrowser")}));
        QVERIFY(!madeForDesk(QStringLiteral("io.github.oncrumpet.browser"), {QStringLiteral("Network"), QStringLiteral("WebBrowser")}));
        QVERIFY(!madeForDesk(QStringLiteral("crumpet-web-1"), {QStringLiteral("Network"), QStringLiteral("WebBrowser")}));
        QVERIFY(!madeForDesk(QStringLiteral("tv.kodi.Kodi"), {QStringLiteral("AudioVideo"), QStringLiteral("Player"), QStringLiteral("TV")}));
        QVERIFY(!madeForDesk(QStringLiteral("org.example.Draw"), {QStringLiteral("Graphics"), QStringLiteral("Game")}));
        QVERIFY(!madeForDesk(QString(), {QStringLiteral("Office")}));
        QVERIFY(stopsUnderMenu(QStringLiteral("org.supertuxproject.SuperTux"), {QStringLiteral("Game"), QStringLiteral("ArcadeGame")}));
        QVERIFY(!stopsUnderMenu(QStringLiteral("com.valvesoftware.Steam"), {QStringLiteral("Network"), QStringLiteral("Game")}));
        QVERIFY(!stopsUnderMenu(QStringLiteral("io.github.oncrumpet.browser"), {QStringLiteral("Network"), QStringLiteral("WebBrowser")}));
        const QStringList office{QStringLiteral("Office")};
        QVERIFY(beginsWithPointer(QStringLiteral("org.example.Letter"), office, {}));
        QVERIFY(beginsWithPointer(QStringLiteral("org.example.Letter"), office, {QStringLiteral("controller")}));
        QVERIFY(!beginsWithPointer(QStringLiteral("org.example.Letter"), office, {QStringLiteral("mouse")}));
        QVERIFY(!beginsWithPointer(QStringLiteral("org.example.Letter"), office, {QStringLiteral("controller"), QStringLiteral("keyboard")}));
        QVERIFY(beginsWithPointer(QStringLiteral("org.tuxpaint.Tuxpaint"), {}, {QStringLiteral("keyboard")}));
        QVERIFY(!beginsWithPointer(QStringLiteral("tv.kodi.Kodi"), {QStringLiteral("AudioVideo")}, {}));
        QVERIFY(endsWhenLeft(QStringLiteral("io.github.oncrumpet.photos")));
        QVERIFY(!endsWhenLeft(QStringLiteral("io.github.oncrumpet.browser")));
        QVERIFY(!endsWhenLeft(QStringLiteral("io.github.oncrumpet.market")));
        QVERIFY(!endsWhenLeft(QStringLiteral("io.github.oncrumpet.browser.app-0123")));
        QVERIFY(!endsWhenLeft(QStringLiteral("tv.kodi.Kodi")));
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
    void anOldControllerHasOkAndBack()
    {
        // As the kernel numbers them, from the first button on (HID: 1, Linux: 0x120).
        QCOMPARE(buttonOfJoystick(0x120 + 2), 0x130);
        QCOMPARE(buttonOfJoystick(0x120 + 1), 0x131);
        QCOMPARE(buttonOfJoystick(0x120 + 9), 0x13b);
        QCOMPARE(buttonOfJoystick(0x120), 0);
    }
    void aPedalIsNoStick()
    {
        const auto counted = [](std::initializer_list<double> way) {
            JoystickAxis axis;
            QList<bool> did;
            for (const double far : way)
                did << axis.counts(far);
            return did;
        };
        QCOMPARE(counted({0, 1, 0, -1}), QList<bool>({true, true, true, true}));
        // Pressed all the way and let go, slowly and fast.
        QCOMPARE(counted({1, 0.99, 0, -1, 0, 1}), QList<bool>({false, false, false, false, false, false}));
        QCOMPARE(counted({-0.98, -0.5, 0, 1, -1}), QList<bool>({false, false, false, false, false}));
        // A cross that was pressed before it had said anything loses only that.
        QCOMPARE(counted({1, 0.004, 1, 0.004, -1}), QList<bool>({false, true, true, true, true}));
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
    }
    void whenAProgramStarted()
    {
        QCOMPARE(startOf("812 (a) b (c) S 1 812 812 0 -1 4194304 1 2 3 4 5 6 7 8 20 0 3 0 424242 1000 10\n"), 424242);
        QCOMPARE(startOf("812 (cut off) S 1 812"), 0);
        QCOMPARE(startOf({}), 0);
        QVERIFY(mayShow(QStringLiteral("a"), {}, {QStringLiteral("a")}));
        QVERIFY(mayShow({}, QStringLiteral("a"), {QStringLiteral("a")}));
        QVERIFY(!mayShow({}, {}, {QStringLiteral("a")}));
    }
    void closingAnAppLeadsWhereItCameFrom()
    {
        const Shown a{"a", "photos", 1, {}}, b{"b", "remote", 2, "a"}, gone;
        QCOMPARE(cameFrom({"b", "remote", 2, {}}, a, false, false), QString("a"));
        // From the home screen or its menu, also when it was opened from an app before.
        QCOMPARE(cameFrom(b, gone, true, false), QString());
        QCOMPARE(cameFrom(b, {"c", "market", 3, {}}, false, true), QString());
        // Three deep: when c closes, b keeps its own way back.
        QCOMPARE(cameFrom({"c", "market", 3, {}}, b, false, false), QString("b"));
        QCOMPARE(cameFrom(b, gone, false, false), QString("a"));
        // The same app with another window.
        QCOMPARE(cameFrom({"b2", "remote", 2, {}}, b, false, false), QString("a"));
        QCOMPARE(cameFrom({"a2", "photos", 1, {}}, a, false, false), QString());
        // Two programs without an entry are not one app.
        QCOMPARE(cameFrom({"y", "", 5, {}}, {"x", "", 4, {}}, false, false), QString("x"));
        QCOMPARE(cameFrom({"x2", "", 4, {}}, {"x", "", 4, "a"}, false, false), QString("a"));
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
    void howAVideoDid()
    {
        const auto did = [](const char *state) { return howVideoDid(QJsonDocument::fromJson(state).object().toVariantMap()); };
        QCOMPARE(did(R"({"broken":false,"filter":"","tooSlow":false,"video":false})"), "waiting");
        QCOMPARE(did(R"({"broken":false,"filter":"fsrcnnx","tooSlow":false,"video":true})"), "fsrcnnx");
        QCOMPARE(did(R"({"broken":false,"filter":"lanczos","tooSlow":true,"video":true})"), "slow");
        QCOMPARE(did(R"({"broken":true,"filter":"fsrcnnx","tooSlow":false,"video":true})"), "broken");
        QCOMPARE(did(""), "broken");
    }
    void everyGameOnTheListCanCome()
    {
        QFile file(QFINDTESTDATA("../ui/Games.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        static const QRegularExpression id(QStringLiteral("\\{ id: \"((?!io[.]github[.]oncrumpet)[^\"]+)\""));
        int games = 0;
        for (const auto &found : id.globalMatch(QString::fromUtf8(file.readAll()))) {
            const QString name = found.captured(1);
            QVERIFY2(!addingOf(name).isEmpty(), qPrintable(name));
            QVERIFY2(keepsOneForEach(name, QStringLiteral("/var/lib/flatpak/exports/share/applications/") + name + QStringLiteral(".desktop")), qPrintable(name));
            ++games;
        }
        QCOMPARE(games, 5);
    }
    void volumeStaysInItsRange()
    {
        QCOMPARE(volumeStep(98, 5), 100);
        QCOMPARE(volumeStep(3, -5), 0);
    }
    void whatAnAppSaysAboutItsWork()
    {
        QCOMPARE(percentDone({{"progress", 0.456}, {"progress-visible", true}}), 45);
        QCOMPARE(percentDone({{"progress", 0.999}, {"progress-visible", true}}), 99);
        QCOMPARE(percentDone({{"progress", 0.5}, {"progress-visible", false}}), -1);
        QCOMPARE(percentDone({{"progress", 0.5}}), -1);
        QCOMPARE(percentDone({{"progress", 7.0}, {"progress-visible", true}}), -1);
        QCOMPARE(percentDone({{"progress", qQNaN()}, {"progress-visible", true}}), -1);
    }
    void aSlowAnswerDoesNotUndoAPress()
    {
        QVERIFY(volumeSettled(35, 35, 1));
        QVERIFY(!volumeSettled(35, 40, 1));
        QVERIFY(!volumeSettled(35, 40, 9));
        QVERIFY(volumeSettled(35, 40, 10));
    }
    void soundInPlainWords()
    {
        const auto built = QStringLiteral("alsa_output.pci-0000_00_1f.3.analog-stereo");
        QCOMPARE(soundFrom(built, QStringLiteral("analog-output-speaker"), QStringLiteral("internal")), QStringLiteral("speakers"));
        QCOMPARE(soundFrom(built, QStringLiteral("analog-output-headphones"), QStringLiteral("internal")), QStringLiteral("headphones"));
        QCOMPARE(soundFrom(built, QString(), QString()), QStringLiteral("speakers"));
        QCOMPARE(soundFrom(QStringLiteral("alsa_output.pci-0000_01_00.1.hdmi-stereo-extra1"), QStringLiteral("hdmi-output-1"), QString()), QStringLiteral("tv"));
        QCOMPARE(soundFrom(QStringLiteral("alsa_output.pci-0000_00_1f.3.iec958-stereo"), QStringLiteral("iec958-stereo-output"), QString()), QStringLiteral("digital"));
        QCOMPARE(soundFrom(QStringLiteral("alsa_output.usb-Jabra_Link-00.analog-stereo"), QStringLiteral("analog-output"), QString()), QString());
        QCOMPARE(soundFrom(QStringLiteral("bluez_output.AA_BB.1"), QStringLiteral("headphone-output"), QStringLiteral("headphone")), QString());
    }
    void aCardHasSeveralWaysOut()
    {
        const auto ways = [](const char *profile) { return soundWays(QString::fromLatin1(profile)); };
        QCOMPARE(ways("output:hdmi-stereo"), QStringList({"hdmi"}));
        QCOMPARE(ways("output:hdmi-stereo-extra2+input:analog-stereo"), QStringList({"hdmi-extra2"}));
        // With more speakers it is the same plug.
        QCOMPARE(ways("output:hdmi-surround71-extra1"), QStringList({"hdmi-extra1"}));
        QCOMPARE(ways("output:analog-surround-51+input:analog-stereo"), QStringList({"analog"}));
        QCOMPARE(ways("output:iec958-ac3-surround-51"), QStringList({"iec958"}));
        QCOMPARE(ways("output:analog-stereo+output:iec958-stereo"), QStringList({"analog", "iec958"}));
        for (const char *none : {"input:analog-stereo", "off", "pro-audio", "HiFi (HDMI1, Headphones)", "a2dp-sink", ""})
            QVERIFY2(ways(none).isEmpty(), none);
    }
    void anOutputIsAWayOutOfItsCard()
    {
        const QString card = QStringLiteral("alsa_card.pci-0000_00_1f.3"), out = QStringLiteral("alsa_output.pci-0000_00_1f.3.");
        QVERIFY(soundIs(out + "hdmi-stereo", card, "hdmi"));
        QVERIFY(soundIs(out + "hdmi-surround-extra1", card, "hdmi-extra1"));
        QVERIFY(!soundIs(out + "hdmi-stereo-extra1", card, "hdmi"));
        QVERIFY(!soundIs(out + "analog-stereo", card, "hdmi"));
        QVERIFY(!soundIs("alsa_output.pci-0000_00_1f.30.hdmi-stereo", card, "hdmi"));
        QVERIFY(!soundIs("bluez_output.AA_BB.1", card, "hdmi"));
        QVERIFY(!soundIs("auto_null", "", "hdmi"));
    }
    void aStoppedVideoIsFoundAgain()
    {
        const auto tabs = [](const QByteArray &url, const QByteArray &more) { return QByteArray("{\"tabs\":[{\"url\":\"https://example.org/\",\"title\":\"\"},{\"url\":\"" + url + "\",\"title\":\"YouTube\"" + more + "}]}"); };
        const QByteArray film = "https://www.youtube.com/tv?a=7#/watch?list=x&v=aqz-KE-bpKQ", stopped = ",\"video\":{\"at\":80,\"length\":635},\"front\":true";
        QCOMPARE(leftVideo(tabs(film, stopped)), QStringLiteral("https://www.youtube.com/tv#/watch?v=aqz-KE-bpKQ&t=80"));
        QCOMPARE(leftVideo(tabs(film, ",\"front\":true")), QString()); // not begun, or over
        QCOMPARE(leftVideo(tabs(film, ",\"video\":{\"at\":80,\"length\":635}")), QString()); // something else was in front
        QCOMPARE(leftVideo(tabs("https://www.youtube.com/tv#/", stopped)), QString());
        QCOMPARE(leftVideo(tabs("https://example.org/tv#/watch?v=aqz-KE-bpKQ", stopped)), QString());
        QCOMPARE(leftVideo(tabs("https://www.youtube.com/tv#/watch?v=aqz-KE-bpKQ%26x", stopped)), QString());
        for (const char *odd : {"", "[]", "{\"tabs\":3}", "{\"tabs\":[3]}"})
            QCOMPARE(leftVideo(odd), QString());
        QTemporaryDir folder;
        QFile file(folder.filePath("tabs.json"));
        QCOMPARE(leftVideoIn(file.fileName()), QString());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(tabs(film, stopped));
        file.close();
        QVERIFY(!leftVideoIn(file.fileName()).isEmpty());
        QVERIFY(file.open(QIODevice::ReadWrite) && file.setFileTime(QDateTime::currentDateTime().addDays(-16), QFileDevice::FileModificationTime));
        file.close();
        QCOMPARE(leftVideoIn(file.fileName()), QString());
    }
    void theBrowserIsCalledAfterItsSite()
    {
        const QString tube = QStringLiteral("youtube.com"), same = QStringLiteral("https://www.youtube.com/tv?a=1#/search?q=knitting");
        QVERIFY(isStillOn(tube, false, same));
        QVERIFY(isStillOn(tube, true, same));
        QVERIFY(isStillOn(tube, false, QStringLiteral("https://pluto.tv/live-tv"))); // somebody went there in the browser itself
        QVERIFY(!isStillOn(tube, true, QStringLiteral("https://pluto.tv/live-tv")));
        QVERIFY(!isStillOn(tube, true, QStringLiteral("https://notyoutube.com/")));
        QVERIFY(!isStillOn(tube, true, QString())); // its own first page
    }
    void windowsOfOneAppAreToldApart()
    {
        const QString cast = QStringLiteral("Cast to this TV"), film = QStringLiteral("Sea"), browser = QStringLiteral("Browser");
        QCOMPARE(namesOf({{cast, film}, {browser, QStringLiteral("News")}, {cast, cast}}), QStringList({film, browser, cast}));
        QCOMPARE(namesOf({{cast, film}}), QStringList({cast})); // Alone, it is the app.
        QCOMPARE(namesOf({{cast, QStringLiteral(" ")}, {cast, QString()}}), QStringList({cast, cast}));
    }
};
QTEST_GUILESS_MAIN(DecideTest)
#include "decide.moc"
