#include "../src/decide.h"
#include <QTest>
using namespace decide;

class DecideTest : public QObject
{
    Q_OBJECT
    const QString market = "io.github.oncrumpet.market", browser = "io.github.oncrumpet.browser";
private Q_SLOTS:
    void whatCameWithTheSystemIsATool()
    {
        const auto place = [](const App &app, QStringList home = {}, QStringList removed = {}) { return placeOf(app, home, removed); };
        QCOMPARE(place({"assistant", "/usr/share/applications/assistant.desktop"}), Place::Tool);
        QCOMPARE(place({market, "/usr/share/applications/m.desktop"}), Place::Home);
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
    }
    void volumeStaysInItsRange()
    {
        QCOMPARE(volumeStep(98, 5), 100);
        QCOMPARE(volumeStep(3, -5), 0);
    }
};
QTEST_GUILESS_MAIN(DecideTest)
#include "decide.moc"
