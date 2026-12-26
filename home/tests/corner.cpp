// The small second picture: what KWin's script does with the windows, and what happens to an app's sound.
#include "../src/silence.h"
#include <QFile>
#include <QJSEngine>
#include <QTest>

// KWin as the script sees it. A window takes a new size at once, but not under its smallest one.
static const char *kwin = R"JS(
var KWin = { MaximizeArea: 1, FullScreenArea: 2 }
var timers = [], placed = [], signal = () => { const all = []; return { connect: one => all.push(one), emit: () => all.forEach(one => one()) } }
var place = { window: "", spot: "bottom right" }, press
function QTimer() { this.timeout = signal(); this.active = false; this.start = () => this.active = true; this.stop = () => this.active = false; timers.push(this) }
function tick(times) { for (let i = 0; i < times; i++) timers.filter(one => one.active).forEach(one => { if (one.singleShot) return; one.timeout.emit() }) }
function registerShortcut(name, text, keys, then) { press = then }
function callDBus(service, path, name, method, ...rest) { if (method === "Place") rest[0](JSON.stringify(place)); else placed.push(rest.join(" ")) }
function make(id, more) {
    let frame = { x: 0, y: 0, width: 1920, height: 1080 }
    const window = { internalId: id, resourceClass: id, normalWindow: true, dialog: false, popupWindow: false, transient: false, maximizable: true, deleted: false, minimized: false,
        fullScreen: true, noBorder: false, keepAbove: false, keepBelow: false, opacity: 1, least: 0, quiet: false, stuck: false, get minSize() { return this.quiet ? { width: 0, height: 0 } : { width: this.least, height: this.least } },
        frameGeometryChanged: signal(), minimizedChanged: signal(), fullScreenChanged: signal(), closed: signal(),
        setMaximize(on) { if (on) this.frameGeometry = { x: 0, y: 0, width: 1920, height: 1080 } },
        get frameGeometry() { return frame },
        set frameGeometry(to) { if (this.stuck) return; frame = { x: to.x, y: to.y, width: Math.max(to.width, this.least), height: Math.max(to.height, this.least) }; this.frameGeometryChanged.emit() } }
    return Object.assign(window, more)
}
var all = [make("io.github.oncrumpet.home"), make("film"), make("hives")]
// As in KWin, what is kept below is under all else, and what is kept above is over it.
var workspace = { get stackingOrder() { const layer = one => one.keepBelow ? 0 : one.keepAbove ? 2 : 1; return [...all].sort((a, b) => layer(a) - layer(b)) }, activeWindow: all[1], clientArea: () => ({ x: 0, y: 0, width: 1920, height: 1080 }), windowList: () => all, windowAdded: { connect: then => { workspace.add = one => { all.push(one); then(one) } } } }
function ring(window, spot) { place = { window: window, spot: spot || "bottom right" }; press(); tick(1) }
function at(id) { const f = all.find(one => one.internalId === id).frameGeometry; return [f.x, f.y, f.width, f.height].join(" ") }
function layers() { return all.map(one => one.keepAbove ? "+" : one.keepBelow ? "-" : "0").join("") }
)JS";

class CornerTest : public QObject
{
    Q_OBJECT
    std::unique_ptr<QJSEngine> m_js;
    QString say(const QString &what)
    {
        const QJSValue said = m_js->evaluate(what);
        return said.isError() ? QStringLiteral("error: ") + said.toString() : said.toString();
    }
private Q_SLOTS:
    void init()
    {
        QFile script(QStringLiteral(SCRIPT));
        QVERIFY(script.open(QIODevice::ReadOnly));
        m_js = std::make_unique<QJSEngine>();
        const QJSValue said = m_js->evaluate(QString::fromUtf8(kwin) + QString::fromUtf8(script.readAll()));
        QVERIFY2(!said.isError(), qPrintable(said.toString()));
    }
    void itGoesToItsCornerOverTheOthers()
    {
        say(QStringLiteral("ring('hives')"));
        QCOMPARE(say(QStringLiteral("at('hives')")), QStringLiteral("1301 713 576 324"));
        QCOMPARE(say(QStringLiteral("placed.join()")), QStringLiteral("hives small"));
        // All others below it, or KWin has the full screen in use over it.
        QCOMPARE(say(QStringLiteral("layers()")), QStringLiteral("--+"));
        QCOMPARE(say(QStringLiteral("all[2].fullScreen")), QStringLiteral("true"));
        say(QStringLiteral("ring('hives', 'top left')"));
        QCOMPARE(say(QStringLiteral("at('hives')")), QStringLiteral("43 43 576 324"));
        QCOMPARE(say(QStringLiteral("placed.length")), QStringLiteral("1"));
        // So is what opens now.
        say(QStringLiteral("workspace.add(make('game'))"));
        QCOMPARE(say(QStringLiteral("layers()")), QStringLiteral("--+-"));
    }
    // The home screen has a place where it covers no tile. Back in its corner, it is as large as it was there.
    void theHomeScreenHasAPlaceForIt()
    {
        say(QStringLiteral("ring('hives'); place.at = [0.65, 0.125, 0.25, 0.25]; press()"));
        QCOMPARE(say(QStringLiteral("at('hives')")), QStringLiteral("1248 135 480 270"));
        // One of a size of its own does not get out of it.
        say(QStringLiteral("all[2].frameGeometry = { x: 0, y: 0, width: 900, height: 500 }"));
        QCOMPARE(say(QStringLiteral("at('hives')")), QStringLiteral("1248 135 480 270"));
        say(QStringLiteral("ring('hives')"));
        QCOMPARE(say(QStringLiteral("at('hives')")), QStringLiteral("1301 713 576 324"));
        QCOMPARE(say(QStringLiteral("placed.length")), QStringLiteral("1"));
        // One that cannot be as small as that stays in its corner, where there is room for it.
        say(QStringLiteral("all[2].least = 500; all[2].frameGeometry = { x: 0, y: 0, width: 500, height: 500 }; place.at = [0.65, 0.125, 0.25, 0.25]; press()"));
        QCOMPARE(say(QStringLiteral("at('hives')")), QStringLiteral("1301 537 576 500"));
    }
    void placesAreChanged()
    {
        say(QStringLiteral("ring('hives'); ring('film')"));
        QCOMPARE(say(QStringLiteral("layers()")), QStringLiteral("-+-"));
        QCOMPARE(say(QStringLiteral("at('hives')")), QStringLiteral("0 0 1920 1080"));
        QCOMPARE(say(QStringLiteral("at('film')")), QStringLiteral("1301 713 576 324"));
        say(QStringLiteral("ring('')"));
        QCOMPARE(say(QStringLiteral("layers()")), QStringLiteral("000"));
        QCOMPARE(say(QStringLiteral("at('film')")), QStringLiteral("0 0 1920 1080"));
    }
    void oneThatStaysLargeIsSaidSo()
    {
        say(QStringLiteral("all[1].least = 1000; ring('film'); tick(20)"));
        QCOMPARE(say(QStringLiteral("placed.join()")), QStringLiteral("film cannot")); // It says so itself: nobody has to wait long.
        // One that got smaller, but not enough.
        say(QStringLiteral("ring(''); placed = []; all[1].least = 1000; all[1].quiet = true; ring('film'); tick(118)"));
        QCOMPARE(say(QStringLiteral("placed.length")), QStringLiteral("0"));
        say(QStringLiteral("tick(5)"));
        QCOMPARE(say(QStringLiteral("placed.join()")), QStringLiteral("film cannot"));
        // One that does nothing may only be slow.
        say(QStringLiteral("ring(''); placed = []; all[1].least = 0; all[1].stuck = true; ring('film'); tick(121)"));
        QCOMPARE(say(QStringLiteral("placed.join()")), QStringLiteral("film late"));
        // Its window closes while it is waited for.
        say(QStringLiteral("ring(''); all[1].stuck = false; all.pop(); ring('hives')"));
        QCOMPARE(say(QStringLiteral("layers()")), QStringLiteral("00"));
    }
    void oneThatLeftTheScreenIsWoken()
    {
        say(QStringLiteral("all[2].minimized = true; place = { window: 'hives', spot: 'bottom right' }; press()"));
        QCOMPARE(say(QStringLiteral("all[2].minimized + ' ' + all[2].opacity + ' ' + workspace.activeWindow.internalId")), QStringLiteral("false 0 hives"));
        say(QStringLiteral("tick(1)"));
        QCOMPARE(say(QStringLiteral("all[2].opacity")), QStringLiteral("1"));
        // One that is slow gets the keys again, since it may not have drawn while it had them.
        say(QStringLiteral("ring(''); placed = []; all[1].minimized = true; workspace.activeWindow = make('crumpet-menu'); all[2].minimized = true; all[2].stuck = true; ring('hives'); workspace.activeWindow = all[0]; tick(38)"));
        QCOMPARE(say(QStringLiteral("workspace.activeWindow.internalId + ' ' + all[2].opacity")), QStringLiteral("io.github.oncrumpet.home 0"));
        say(QStringLiteral("tick(2)"));
        QCOMPARE(say(QStringLiteral("workspace.activeWindow.internalId")), QStringLiteral("hives"));
        say(QStringLiteral("all[2].stuck = false; all[2].frameGeometry = all[2].frameGeometry; tick(1)"));
        QCOMPARE(say(QStringLiteral("placed.join() + ' ' + all[2].opacity")), QStringLiteral("hives small 1"));
        // One that does not get there is off the screen again, as it was.
        say(QStringLiteral("ring(''); placed = []; all[2].minimized = true; all[2].stuck = true; ring('hives'); tick(121); workspace.activeWindow = all[0]; ring('')"));
        QCOMPARE(say(QStringLiteral("placed.join() + ' ' + all[2].minimized")), QStringLiteral("hives late true"));
        // But not when somebody opens it meanwhile.
        say(QStringLiteral("ring('hives'); workspace.activeWindow = all[2]; ring('')"));
        QCOMPARE(say(QStringLiteral("all[2].minimized + ' ' + all[2].opacity")), QStringLiteral("false 1"));
        say(QStringLiteral("all[2].minimized = true"));
        // Not while somebody uses what they opened since.
        say(QStringLiteral("workspace.activeWindow = all[0]; ring('hives'); all[1].minimized = false; workspace.activeWindow = all[1]; tick(80)"));
        QCOMPARE(say(QStringLiteral("workspace.activeWindow.internalId + ' ' + all[2].opacity")), QStringLiteral("film 0"));
        // And the same when it is not waited for any longer.
        say(QStringLiteral("ring(''); tick(5)"));
        QCOMPARE(say(QStringLiteral("all[2].minimized + ' ' + all[2].opacity")), QStringLiteral("true 1"));
        // Its place changes between the script's answer and the home screen's.
        say(QStringLiteral("ring('hives'); tick(121); workspace.activeWindow = all[1]; ring('hives', 'top left'); ring('')"));
        QCOMPARE(say(QStringLiteral("all[2].minimized + ' ' + all[2].opacity")), QStringLiteral("true 1"));
        say(QStringLiteral("all[2].stuck = false; ring('hives'); tick(1)"));
        // It leaves again by itself, since it lost the front.
        say(QStringLiteral("all[2].minimized = true; all[2].minimizedChanged.emit()"));
        QCOMPARE(say(QStringLiteral("all[2].minimized")), QStringLiteral("false"));
    }
    void oneThatIsSlowHidesNothing()
    {
        // From behind another one: it is above that at once, and still large.
        say(QStringLiteral("workspace.activeWindow = make('crumpet-menu'); all[1].stuck = true; ring('film')"));
        QCOMPARE(say(QStringLiteral("all[1].opacity + ' ' + at('film')")), QStringLiteral("0 0 0 1920 1080"));
        say(QStringLiteral("all[1].stuck = false; all[1].frameGeometry = all[1].frameGeometry; tick(1)"));
        QCOMPARE(say(QStringLiteral("all[1].opacity + ' ' + placed.join()")), QStringLiteral("1 film small"));
        // From the front it stays to be seen, also under the quick menu, until somebody goes home.
        say(QStringLiteral("ring(''); placed = []; all[2].stuck = true; workspace.activeWindow = make('crumpet-menu'); ring('hives'); tick(5)"));
        QCOMPARE(say(QStringLiteral("all[2].opacity")), QStringLiteral("1"));
        say(QStringLiteral("workspace.activeWindow = all[0]; tick(1)"));
        QCOMPARE(say(QStringLiteral("all[2].opacity")), QStringLiteral("0"));
        say(QStringLiteral("tick(120); ring('')"));
        QCOMPARE(say(QStringLiteral("placed.join() + ' ' + all[2].opacity + ' ' + all[2].minimized")), QStringLiteral("hives late 1 false"));
    }
    void whoIsSilent_data()
    {
        QTest::addColumn<bool>("theirs");
        QTest::addColumn<bool>("muted");
        QTest::addColumn<bool>("listed");
        QTest::addColumn<bool>("shared");
        QTest::addColumn<bool>("restored");
        QTest::addColumn<int>("what");
        using silence::Do;
        QTest::newRow("the small one plays") << true << false << false << true << false << int(Do::Silence);
        QTest::newRow("and is silent") << true << true << true << true << false << int(Do::Nothing);
        QTest::newRow("another app") << false << false << false << false << false << int(Do::Nothing);
        QTest::newRow("somebody silenced it elsewhere") << false << true << false << false << false << int(Do::Nothing);
        QTest::newRow("it is large again") << false << true << true << false << false << int(Do::Restore);
        QTest::newRow("another that the sound server takes for it") << false << true << true << true << false << int(Do::Restore);
        QTest::newRow("the small one is still written down") << false << false << true << true << true << int(Do::Nothing);
        QTest::newRow("all is as before") << false << false << true << false << true << int(Do::CrossOut);
        // The small one ended silent, and one that was never silent has its key: the server still keeps the silence for the next.
        QTest::newRow("another with its key was always heard") << false << false << true << false << false << int(Do::Nothing);
    }
    void whoIsSilent()
    {
        QFETCH(bool, theirs);
        QFETCH(bool, muted);
        QFETCH(bool, listed);
        QFETCH(bool, shared);
        QFETCH(bool, restored);
        QFETCH(int, what);
        QCOMPARE(int(silence::about(theirs, muted, listed, shared, restored)), what);
    }
    // As WirePlumber does it, or it would keep an app silent that is not written down here.
    void howASoundIsKnownAgain()
    {
        QVariantMap says{{QStringLiteral("node.name"), QStringLiteral("n")}, {QStringLiteral("media.name"), QStringLiteral("m")}, {QStringLiteral("application.process.binary"), QStringLiteral("b")}};
        QCOMPARE(silence::keyOf(says), QStringLiteral("media.name:m"));
        says[QStringLiteral("application.name")] = QStringLiteral("Chromium");
        QCOMPARE(silence::keyOf(says), QStringLiteral("application.name:Chromium"));
        says[QStringLiteral("application.id")] = QStringLiteral("a");
        QCOMPARE(silence::keyOf(says), QStringLiteral("application.id:a"));
        QCOMPARE(silence::keyOf({}), QString());
    }
};

QTEST_GUILESS_MAIN(CornerTest)
#include "corner.moc"
