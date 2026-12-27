// Back on the home screen returns to the app one came from.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    property string went
    property int calledOff: 0
    property string named
    property var called: []
    // Found by their names, as the real ones are.
    QtObject { id: apps; property var home: [{ id: "a", name: "A" }]; property var others: []; property var tools: []; property var starting: ({}); function arrived() {} function callOff() { top.calledOff++; starting = {} } function pictureOf(id) { return "" } property string opened; function site() { return opened } property string kept; function leftVideo() { return kept } function start(id) { top.called = [id] } function startWith(id, address) { top.called = [id, address] } }
    QtObject { id: windows; property bool atHome: true; function goHome() { top.went = "home" } property var open: [{ id: "a", window: "first", name: "A" }, { id: "b", window: "second", name: "B" }]; function callBrowser(host, name) { top.named = host + " " + name } function goTo(window) { top.went = window } function windowOf(id) { const its = (seen.open || []).find(one => one.id === id); return its ? its.window : "" }
        // As with the real one, a text that asks for a window is not told when one opens.
        readonly property var seen: ({}); onOpenChanged: seen.open = open; Component.onCompleted: seen.open = open }
    QtObject { id: device; property real size: 1; property bool contrast: false; property bool calm: true; property bool showTools: false; property bool suggests: false; property var refused: []; function refuse(id) { refused = [...refused, id] } property var liked: []; function like(id, on) { liked = liked.filter(one => one !== id).concat(on ? [id] : []) } property var news: ({}); property string machine }
    QtObject { id: place; property string country; property string language: "en"; property bool rightToLeft: false }
    QtObject { id: pads; property var buttons: ({}) }
    // What the buttons at the top show.
    QtObject { id: network; property string kind: "cable"; property int strength }
    QtObject { id: sound; property bool muted: false; property bool works: true }
    QtObject { id: bells; property var glance: ({}) }
    QtObject { id: bluetooth; property bool able: false; property var devices: [] }
    QtObject { id: family; property bool works: false; property bool canPin: false; property var children: [] }
    QtObject { id: playing; property bool plays: false; property var now: ({}) }
    QtObject { id: corner; property var now: ({}) }
    HomePage { id: page; anchors.fill: parent; focus: true }
    Item { id: other }
    Component { id: again; HomePage {} }

    TestCase {
        name: "Back"
        when: windowShown
        function init() { top.went = ""; page.cameBackAt = 0; top.calledOff = 0; windows.atHome = true; apps.starting = {}; place.country = ""; place.language = "en" }
        // Its window can be in front already while the key was on its way to the page that waits for it.
        function test_backLeadsOutOfAnAppThatJustCame() {
            page.toStart()
            windows.atHome = false
            keyClick(Qt.Key_Escape)
            compare(top.went, "home")
            top.went = ""
            apps.starting = { id: "b", name: "B" }
            keyClick(Qt.Key_Escape)
            compare(top.calledOff, 1)
            compare(top.went, "home")
        }
        function test_backWhileItStarts() {
            apps.starting = { id: "b", name: "B" }
            keyClick(Qt.Key_Escape)
            compare(top.calledOff, 1)
            compare(top.went, "")
        }
        // They count their presses: an app that opens moves no other row.
        function test_whatIsOpenPushesNothingDown() {
            const before = windows.open
            apps.others = [{ id: "c", name: "C" }]
            windows.open = []
            const rows = page.shown.map(row => row.name)
            windows.open = before
            compare(page.shown.map(row => row.name), [...rows, "open"])
            compare(rows, ["home", "others"])
            apps.others = []
        }
        function test_whatWasRemovedIsNotSuggested() {
            const before = apps.home, names = () => page.starters.map(one => one.id)
            apps.home = [...before, { id: page.browser, name: "Crumpet Browser" }]
            device.suggests = true
            verify(names().includes("youtube"))
            // The website that Crumpet Market added has a name of its own only for people.
            const added = { id: "crumpet-web-1", name: "YouTube", web: "own" }
            compare(page.ideaOf(added).id, "youtube")
            compare(page.ideaOf({ id: "org.example.App", name: "YouTube", web: "" }), null)
            compare(page.ideaOf({ id: "net.supertuxkart.SuperTuxKart", name: "Kart" }).name, "SuperTuxKart")
            // The ready-made one stays when that goes. An app that is removed is not offered again.
            page.removing(added)
            compare(device.refused, [])
            page.removing({ id: "net.supertuxkart.SuperTuxKart", name: "Kart" })
            compare(device.refused, ["net.supertuxkart.SuperTuxKart"])
            // Also not when somebody likes games.
            device.liked = ["net.supertuxkart.SuperTuxKart", "youtube"]
            page.removing({ id: "net.supertuxkart.SuperTuxKart", name: "Kart" })
            compare(device.liked, ["youtube"])
            device.liked = []
            device.refused = ["net.supertuxkart.SuperTuxKart"]
            device.refuse("youtube")
            verify(!names().includes("youtube") && names().includes("sites"))
            device.refused = []
            // Free channels only where they are.
            for (const [country, there] of [["US", true], ["DE", true], ["GB", false], ["JP", false], ["", false]]) {
                place.country = country
                compare(names().includes("freetv"), there, country)
            }
            // News from there, and no tile where nobody is known who shows them.
            for (const [country, who] of [["CA", "CBC News"], ["IE", "Sky News"], ["CL", "DW News"], ["CN", "CCTV-13"], ["AT de", "euronews"], ["CA fr", "FRANCE 24"], ["CL es", "DW Español"], ["TW zh", "華視新聞"], ["CN zh", "CCTV-13"], ["RU ru", ""]]) {
                // In a language they can follow.
                [place.country, place.language] = [...country.split(" "), "en"]
                const news = page.starters.find(one => one.id === "tvnews")
                compare(!!news, !!who, country)
                if (news) verify(news.about.startsWith(who + " ") && (country.startsWith("CN") ? /^https:\/\/tv\.cctv\.com\/live\/cctv13\/$/ : /^https:\/\/www\.youtube\.com\/tv#\/channel\?c=UC[\w-]{22}$/).test(news.web), news.web)
            }
            verify(/^https:\/\/www\.youtube\.com\/tv\?a=\d+#\/channel\?c=UC1$/.test(page.anew("https://www.youtube.com/tv#/channel?c=UC1")))
            compare(page.anew("https://pluto.tv/live-tv"), "https://pluto.tv/live-tv")
            // In Chinese nothing was found that suits everybody, so it searches, in the signs of the place.
            for (const [country, has, words] of [["CA", "tvnews zhseries zhopera", "官方频道"], ["HK", "tvnews zhseries zhopera", "官方頻道"], ["TW", "zhseries zhopera tvnews", "官方頻道"], ["CN", "tvnews zhseries zhopera", ""], ["", "", ""]]) {
                [place.country, place.language] = [country, "zh"]
                const own = page.starters.filter(one => /^(tvnews|zh)/.test(one.id))
                compare(own.map(one => one.id).sort().join(" "), has.split(" ").sort().join(" "), country)
                verify(own.every(one => one.name && one.about && one.sign && one.colour))
                if (words) verify(own.find(one => one.id === "zhseries").web.endsWith("+" + words))
            }
            verify(/^https:\/\/www\.youtube\.com\/tv\?a=\d+#\/search\?q=%E6%88%8F\+a$/.test(page.anew("https://www.youtube.com/tv#/search?q=戏+a")))
            place.country = "NL"
            for (const language of "ar de en es fr hi it ja ko pt".split(" ")) {
                place.language = language
                const news = page.starters.find(one => one.id === "tvnews")
                verify(news && /^https:\/\/www\.youtube\.com\/tv#\/channel\?c=UC[\w-]{22}$/.test(news.web), language)
            }
            place.language = "en"
            device.suggests = false
            apps.home = before
        }
        // It stands first, not twice, and the remote is on it again after a visit to the browser that it opens in.
        function test_whatSomebodyLikesStandsBeforeTheApps() {
            const before = apps.home, open = windows.open, row = () => page.groups[0].list.map(one => one.id)
            apps.home = [...before, { id: page.browser, name: "Crumpet Browser" }]
            device.suggests = true
            device.refused = ["youtube"]
            place.country = "CA"
            device.liked = ["tvnews", "youtube", "gone"]
            compare(row(), ["tvnews", "youtube", "a", page.browser])
            verify(!page.starters.some(one => ["tvnews", "youtube"].includes(one.id)))
            page.toStart()
            compare(page.app.id, "tvnews")
            keyClick(Qt.Key_Right)
            keyClick(Qt.Key_Return)
            compare(top.called[0], page.browser)
            page.leftFor({ id: page.browser, window: "web" })
            page.arrived(false)
            compare(page.app.id, "youtube")
            // Asked for in words: to the tile of that site. Another one has none, so to the browser.
            for (const [site, tile] of [["https://www.youtube.com/tv?a=1#/search?q=knitting", "youtube"], ["https://example.org/", page.browser], ["", page.browser]]) {
                page.toStart()
                page.go("bar")
                apps.opened = site
                page.leftFor({ id: page.browser, window: "web" })
                page.arrived(false)
                compare(page.at + " " + page.app.id, "home " + tile)
            }
            apps.opened = ""
            // One that nobody likes yet, from "Get started".
            page.go("start")
            page.rowOf("start").goTo("freetv")
            keyClick(Qt.Key_Return)
            compare(top.called[0], page.browser)
            page.leftFor({ id: page.browser, window: "web" })
            page.arrived(false)
            compare(page.at + " " + page.app.id, "start freetv")
            page.go("start")
            page.rowOf("start").goTo("sites")
            page.leftFor({ id: page.browser, window: "web" })
            page.arrived(false)
            compare(page.at + " " + page.app.id, "start sites")
            // Its page in Crumpet Market.
            apps.others = [{ id: "io.github.oncrumpet.market", name: "Crumpet Market" }]
            page.go("start")
            page.rowOf("start").goTo("net.supertuxkart.SuperTuxKart")
            page.leftFor({ id: "io.github.oncrumpet.market", window: "market" })
            page.arrived(false)
            compare(page.at + " " + page.app.id, "start net.supertuxkart.SuperTuxKart")
            apps.others = []
            page.toStart()
            keyClick(Qt.Key_Right)
            // The radio is not on the row itself.
            const others = apps.others
            apps.others = [...others, { id: page.radio, name: "Crumpet Radio", web: "" }]
            device.liked = ["tvnews", "youtube", "news"]
            page.toStart()
            keyClick(Qt.Key_Right); keyClick(Qt.Key_Right)
            compare(page.app.id, "news")
            keyClick(Qt.Key_Return)
            compare(top.called, [page.radio, "radio://news"])
            page.leftFor({ id: page.radio, window: "radio" })
            page.arrived(false)
            compare(page.app.id, "news")
            // One of ours is the app itself, in front of the others and there once, also when it is on the row anyway.
            device.liked = ["youtube", page.radio]
            compare(row(), ["youtube", page.radio, "a", page.browser])
            verify(!page.groups[0].list[1].idea)
            // The browser came from somewhere else: the mark goes to its tile, and does not stay on the radio.
            page.toStart()
            page.rowOf("home").goTo(page.radio)
            page.leftFor({ id: page.browser, window: "web" })
            page.arrived(false)
            compare(page.app.id, page.browser)
            const kept = apps.home
            apps.home = [...kept, { id: page.radio, name: "Crumpet Radio" }]
            apps.others = others
            compare(row(), ["youtube", page.radio, "a", page.browser])
            apps.home = kept
            device.liked = ["tvnews", "youtube", "gone"]
            // A row that is switched off takes nothing along that somebody likes.
            device.suggests = false
            compare(row().length, 4)
            place.country = "CN"
            compare(row(), ["tvnews", "a", page.browser]) // YouTube does not open there
            device.liked = device.refused = []
            compare(row(), ["a", page.browser])
            apps.home = before
        }
        function test_theNewsGoesAndTakesNoKeysFromOthers() {
            device.news = { title: "Something is new" }
            page.go("news")
            // The settings hide this page.
            other.forceActiveFocus()
            page.visible = false
            wait(20)
            verify(other.activeFocus)
            page.visible = true
            page.forceActiveFocus()
            compare(page.at, "news")
            wait(20)
            compare(page.at, "news")
            device.news = ({})
            tryCompare(page, "at", "home")
            // Nor is the remote left on it when it went while an app was starting, which hides this page too.
            device.news = { title: "Something is new" }
            page.go("news")
            page.visible = false
            wait(20)
            device.news = ({})
            wait(20)
            page.visible = true
            tryCompare(page, "at", "home")
            keyClick(Qt.Key_Escape)
            compare(top.went, "first")
        }
        function test_newsOpensTheRadioAtItsNews() {
            const radio = "io.github.oncrumpet.radio", before = windows.open
            const news = { id: "news", station: "news" }
            page.begin(news)
            compare(top.called, [radio, "radio://news"])
            compare(top.went, "")
            // It runs already, and may be behind.
            top.called = []
            windows.open = [...before, { id: radio, window: "third", name: "Radio" }]
            page.begin(news)
            compare(top.called, [radio, "radio://news"])
            compare(top.went, "third")
            windows.open = before
        }
        /// Who stopped a video there finds it again, and not the first page.
        function test_theBrowserBesideItsSmallPicture() {
            const browser = "io.github.oncrumpet.browser", before = windows.open, home = apps.home
            apps.home = [{ id: browser, name: "Crumpet Browser" }, { id: "a", name: "A" }]
            windows.open = [...before, { id: browser, window: "third", name: "YouTube" }]
            page.toStart()
            const press = () => { top.went = ""; top.called = []; keyClick(Qt.Key_Return); return top.went || top.called[0] }
            compare(press(), "third")
            corner.now = { window: "third", id: browser }
            compare(press(), browser)
            // Any other app has nothing to show beside its small window.
            keyClick(Qt.Key_Right)
            corner.now = { window: "first", id: "a" }
            compare(press(), "first")
            corner.now = ({})
            windows.open = before
            apps.home = home
            page.toStart()
        }
        function test_aSiteWithAVideoGoesOn() {
            const browser = "io.github.oncrumpet.browser", before = windows.open, tube = page.ideas.find(one => one.id === "youtube")
            const press = (one, again, unplayed) => { if (!unplayed) page.playedAt = apps.opened; top.called = []; top.went = ""; if (!again) page.cameBackAt = 0; page.begin(one); return top.went || top.called[0] }
            apps.opened = tube.web + "?a=1#/"
            compare(press(tube), browser)
            windows.open = [...before, { id: browser, window: "third", name: "Crumpet Browser" }]
            // Nothing played there.
            playing.now = ({})
            compare(press(tube), browser)
            playing.now = { id: "a", title: "Radio 4" }
            compare(press(tube), browser)
            playing.now = { id: browser, title: "youtube.com" }
            compare(press(tube), "third")
            // Pressed twice by mistake, nothing more happens.
            compare(press(tube, true), undefined)
            // Something else is there after all: pressed again, it opens anew.
            page.cameBackAt = Date.now() - 3000
            compare(press(tube, true), browser)
            page.cameBackAt = Date.now() - 21000
            compare(press(tube, true), "third")
            // The last video was somewhere else.
            playing.now = { id: browser, title: "netflix.com" }
            compare(press(tube), browser)
            playing.now = { id: browser, title: "youtube.com" }
            // Another site, or only the news.
            compare(press(page.ideas.find(one => one.id === "freetv")), browser)
            compare(press(Object.assign({}, page.ideas.find(one => one.id === "tvnews"), { web: tube.web + "#/channel?c=x" })), browser)
            apps.opened = tube.web + "?a=1#/channel?c=x"
            compare(press(tube), browser)
            // A search leads back to the video that was chosen there, and only that one does. Its address comes back with its signs.
            place.language = "zh"; place.country = "CA"
            const [series, opera] = ["zhseries", "zhopera"].map(id => page.ideas.find(one => one.id === id))
            apps.opened = series.web.replace("#", "?a=1#")
            compare(press(series), "third")
            compare(press(opera), browser)
            compare(press(tube), "third")
            place.language = "en"; place.country = ""
            // The last video was before this list of results: nothing has been chosen there yet.
            playing.plays = false
            apps.opened = series.web.replace("#", "?a=2#")
            compare(press(series, false, true), browser)
            compare(press(series, false, true), browser)
            playing.plays = true
            compare(press(series, false, true), "third")
            playing.plays = false
            // From its first page after all: at once, also right after it was opened.
            for (const at of [0, Date.now()]) {
                page.cameBackAt = at
                top.called = []; top.went = ""
                page.begin(tube, true)
                compare(top.called[0], browser)
                compare(top.went, "")
            }
            // The same address opened anew: nothing has played there since.
            playing.plays = true
            page.begin(tube, true)
            playing.plays = false
            compare(press(tube, false, true), browser)
            // A live channel has no spot to go back to, and a wrong press there may have opened another page of the site.
            place.country = "CN"
            const news = page.ideas.find(one => one.id === "tvnews")
            verify(news.about.startsWith("CCTV-13 新闻. Press OK"))
            playing.now = { id: browser, title: "tv.cctv.com" }
            apps.opened = news.web
            compare(press(news), browser)
            // Two tiles for one site: each only to its own video.
            place.country = "US"
            const [films, soaps] = ["freetv", "daytime"].map(id => page.ideas.find(one => one.id === id))
            playing.now = { id: browser, title: "pluto.tv" }
            apps.opened = films.web
            compare(press(soaps), browser)
            compare(press(films), "third")
            apps.opened = soaps.web
            compare(press(soaps), "third")
            // The mark goes to the tile that was used.
            const alone = apps.home
            apps.home = [...alone, { id: browser, name: "Crumpet Browser" }]
            device.liked = ["freetv", "daytime"]
            compare(page.siteTile().id, "daytime")
            device.liked = []
            apps.home = alone
            place.country = ""
            playing.now = { id: browser, title: "youtube.com" }
            // Opened in the browser itself.
            apps.opened = ""
            compare(press(tube), "third")
            windows.open = before
            playing.now = ({})
        }
        /// The browser was closed, or the TV was restarted.
        function test_aVideoGoesOnAfterARestart() {
            const before = windows.open, tube = () => page.ideas.find(one => one.id === "youtube"), film = "https://www.youtube.com/tv#/watch?v=aqz-KE-bpKQ&t=80"
            const press = afresh => { top.called = []; page.begin(tube(), afresh); return top.called[1] }
            verify(tube().about.startsWith("No account?"))
            windows.open = [...before, { id: page.browser, window: "third", name: "Crumpet Browser" }]
            apps.kept = film
            windows.open = before
            verify(tube().about.startsWith("Goes on"), tube().about)
            verify(page.goesOn(tube()))
            verify(/^https:\/\/www\.youtube\.com\/tv\?a=\d+#\/watch\?v=aqz-KE-bpKQ&t=80$/.test(press()))
            // Also when it was called off while the browser was still starting.
            verify(press().includes("&t=80"))
            compare(press(true), tube().web)
            // The TV was restarted: nothing closes then.
            const anew = again.createObject(top)
            verify(anew.ideas.find(one => one.id === "youtube").about.startsWith("Goes on"))
            anew.destroy()
            // Only on its own tile, and not while the browser is open.
            top.called = []
            page.begin(page.ideas.find(one => one.id === "freetv"))
            verify(top.called[1].startsWith("https://pluto.tv/"))
            windows.open = [...before, { id: page.browser, window: "third", name: "Crumpet Browser" }]
            compare(press(), tube().web)
            verify(tube().about.startsWith("No account?"))
            windows.open = before
            apps.kept = ""
        }
        function test_theBrowserIsCalledAfterItsVideo() {
            top.named = ""
            playing.now = { id: "a", title: "example.org" }
            compare(top.named, "")
            playing.now = { id: page.browser, title: "youtube.com" }
            compare(top.named, "youtube.com YouTube")
            // The radio plays now. The browser is still where it was.
            playing.now = { id: "a", title: "Radio 4" }
            compare(top.named, "youtube.com YouTube")
            playing.now = { id: page.browser, title: "example.org" }
            compare(top.named, "example.org example.org")
            playing.now = { id: page.browser, title: "example.xn--p1ai" }
            compare(top.named, "example.xn--p1ai example.xn--p1ai")
            // What does not look like a site is no name for it, and the one before is wrong by then.
            for (const title of ["Mr. Smith goes", "192.168.1.7"]) {
                playing.now = { id: page.browser, title: title }
                compare(top.named, title + " ")
            }
            playing.now = ({})
        }
        function test_whatPlaysIsSaidWithItsApp() {
            const a = { id: "a", name: "A", about: "An app" }, tube = page.ideas.find(one => one.id === "youtube")
            compare(page.said(a), "An app")
            playing.now = { id: "a", title: "Radio 4" }
            playing.plays = true
            tryCompare(page, "heard", "Radio 4")
            // Home stops some apps, which takes a moment: that they play is said only when they go on.
            windows.atHome = false
            windows.atHome = true
            compare(page.heard, "")
            tryCompare(page, "heard", "Radio 4")
            compare(page.said(a), "An app") // The title is not read aloud over the music.
            // Home stopped it, and its window is still there.
            playing.plays = false
            verify(page.said(a).startsWith("It has stopped."))
            page.toStart()
            compare(page.app.id, "a")
            verify(top.Window.activeFocusItem.spoken.includes(page.said(a)), "not read aloud")
            const open = windows.open
            windows.open = []
            compare(page.said(a), "An app")
            windows.open = open
            playing.now = { id: "b", title: "Radio 4" }
            compare(page.said(a), "An app")
            // A video in the browser is said with the tile of its site, which stood there before the browser was open.
            apps.kept = ""
            page.lookBack()
            const row = apps.home
            apps.home = [...row, { id: page.browser, name: "Crumpet Browser" }]
            device.liked = ["youtube"]
            page.toStart()
            const line = () => top.Window.activeFocusItem.spoken.join("|")
            verify(line().includes("No account?"), line())
            apps.opened = tube.web + "?a=1#/"
            windows.open = [...open, { id: page.browser, window: "third", name: "Crumpet Browser" }]
            playing.now = { id: page.browser, title: "youtube.com" }
            playing.plays = true
            playing.plays = false
            verify(line().includes("Goes on where"), line())
            verify(page.said(page.ideas.find(one => one.id === "freetv")).startsWith("Free channels"))
            windows.open = open
            playing.now = ({})
            apps.opened = ""
            device.liked = []
            apps.home = row
        }
        function test_upLeadsToFindSomething() {
            const at = () => top.Window.activeFocusItem.spoken[0]
            page.toStart()
            keyClick(Qt.Key_Up)
            compare(at(), "Find something")
            // Also after the remote was on another one.
            keyClick(Qt.Key_Right); keyClick(Qt.Key_Right)
            verify(at() !== "Find something")
            keyClick(Qt.Key_Down)
            compare(page.at, "home")
            keyClick(Qt.Key_Up)
            compare(at(), "Find something")
            page.toStart()
        }
        function test_backReturnsToTheApp() {
            page.toStart()
            compare(page.at, "home")
            keyClick(Qt.Key_Escape)
            compare(top.went, "first")
        }
    }
}
