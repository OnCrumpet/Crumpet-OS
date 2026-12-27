// A child's home screen, with a remote and stand-ins for the apps and the service that keeps the rules.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    readonly property var few: ["a", "b", "c", "d", "e", "f"].map(id => ({ id: id, name: id.toUpperCase() }))
    property var all: few
    // Found by their names, as the real ones are.
    QtObject {
        id: apps
        property var allowed: []
        property var starting: ({})
        property string started
        function forChildren() { return top.all }
        function start(id) { started = id }
        // Games that are not here yet.
        property bool canAdd: false
        property var coming: ({})
        property var far: ({})
        property var removed: []
        function uninstall(id) { removed = [...removed, id] }
        property var added: []
        property var givenUp: []
        property string lock: ""
        property var here: []
        function has(id) { return here.includes(id) }
        function add(id) { added = [...added, id]; coming = Object.assign({}, coming, { [id]: "comes" }) }
        function giveUp(id) { givenUp = [...givenUp, id]; const left = Object.assign({}, coming); delete left[id]; coming = left }
        property var forgotten: []
        function forget(child) { forgotten = [...forgotten, child] }
        readonly property var file: ({ lock: "" }) // as in the real one, nobody hears when this changes
        function browserLock() { return file.lock || lock }
        function leave() {}
        property int calledOff: 0
        function callOff() { calledOff++; starting = {} }
    }
    QtObject {
        id: family
        property var children: []
        readonly property var child: children[0] || null
        property var rules: ({ may_wish: true })
        property var asked: []
        property bool refuses: false
        property bool slow: false          // `late` holds the answers then
        property var late: []
        function ask(what, said) {
            const then = slow && said ? (...answer) => { late = [...late, () => said(...answer)] } : said
            asked = [...asked, what]
            if (refuses) { if (then) then("Not now"); return }
            if (what.do === "look") change({ picture: what.picture })
            if (what.do === "wish") change({ wishes: what.on ? [...child.wishes, what.app] : child.wishes.filter(id => id !== what.app) })
            if (what.do === "aside") change({ aside: what.on ? [...child.aside || [], what.app] : child.aside.filter(id => id !== what.app) })
            if (what.do === "save" && !what.child.id) {
                children = [Object.assign({}, what.child, { id: "new", wishes: [], left: null }), ...children]
                if (then) then("", { saved: "new" })
                return
            }
            if (what.do === "save") change({ apps: what.child.apps, wishes: child.wishes.filter(id => !what.child.apps.includes(id)) })
            if (then) then("")
        }
        function change(what) { children = [Object.assign({}, child, what), ...children.slice(1)] }
    }
    QtObject { id: windows; property bool atHome: true; property string went; function goHome() { went = "home" } property var open: []; function windowOf(id) { return "" } function goTo(window) { went = window } }
    QtObject { id: sound; property bool works: true; property bool muted: false }
    QtObject { id: device; property string time: "7:00" }
    QtObject { id: place; property bool rightToLeft: false }
    ChildHome { id: page; anchors.fill: parent }
    ChildrenSettings { id: settings; page: QtObject { property string section: "children"; property bool activeFocus: true; property var asked: null; property var type: null; function ask(what) { asked = what } function tell(title, text) {} } }
    QtObject { id: shown; property bool on: false; readonly property bool web: on && settings.lines().some(one => one.label === "Every website is open") }
    Sheet { id: sheet }
    SignalSpy { id: grown; target: page; signalName: "wantsApp" }
    SignalSpy { id: trouble; target: page; signalName: "trouble" }
    SignalSpy { id: phone; target: page; signalName: "wantsPhone" }
    SignalSpy { id: mine; target: page; signalName: "mine" }
    SignalSpy { id: loud; target: page; signalName: "wantsSound" }
    SignalSpy { id: wished; target: page; signalName: "wished" }
    SignalSpy { id: more; target: page; signalName: "more" }

    TestCase {
        name: "Child"
        when: windowShown
        function initTestCase() { Child.here = Games.here = apps; Child.all = family }
        function cleanupTestCase() { Child.here = Games.here = Child.all = null }
        function init() {
            top.all = top.few
            family.rules = { may_wish: true }
            family.children = [{ id: "c1", name: "Lily", picture: "rabbit", apps: ["a", "b"], wishes: [], left: null, limits: { school: {}, free: {} } }, { id: "c2", name: "Noah", picture: "owl", apps: [], wishes: [], left: null, limits: { school: {}, free: {} } }]
            family.asked = []
            family.refuses = family.slow = false; family.late = []
            settings.page.section = "children"; settings.page.activeFocus = true
            settings.wanted = {}; settings.draft = settings.refused = null
            apps.allowed = top.all.slice(0, 2)
            apps.started = ""
            apps.canAdd = false
            apps.coming = {}; apps.far = {}; apps.removed = []
            apps.added = []; apps.givenUp = []; apps.forgotten = []; apps.here = []
            apps.lock = ""
            windows.atHome = true; windows.open = []; windows.went = ""
            apps.starting = {}; apps.calledOff = 0
            settings.reset()
            page.toStart()
            grown.clear(); more.clear(); trouble.clear(); phone.clear(); loud.clear(); mine.clear(); wished.clear()
        }
        /// What the remote is on. It has to be something that is seen.
        function at() {
            const one = top.Window.activeFocusItem
            verify(one && one.visible && one.spoken, "the remote is on nothing")
            return one.spoken[0]
        }
        function keys(...all) { for (const key of all) keyClick(key) }
        function test_backLeadsOutOfAnAppThatJustCame() {
            windows.open = [{ id: "a", window: "first", name: "A" }]
            keys(Qt.Key_Escape)
            compare(windows.went, "first")
            windows.atHome = false
            keys(Qt.Key_Escape)
            compare(windows.went, "home")
            windows.went = ""
            apps.starting = { id: "b", name: "B" }
            keys(Qt.Key_Escape)
            compare(apps.calledOff, 1)
            compare(windows.went, "home")
        }
        function test_aWishIsAPicturePressed() {
            keys(Qt.Key_Right, Qt.Key_Right, Qt.Key_Return)
            compare(page.part, "wishes")
            compare(at(), "C")
            keys(Qt.Key_Right, Qt.Key_Return)
            compare(family.child.wishes.join(), "d")
            compare(at(), "D")
            keys(Qt.Key_Return)
            compare(family.child.wishes.join(), "")
            compare(grown.count, 0)
            compare(apps.started, "")
            keys(Qt.Key_Escape)
            compare(at(), page.list[2].name)
        }
        function test_theRemoteIsNeverOnWhatIsGone() {
            // From the lock too, and also when something else than Back ends it.
            for (const end of [() => keyClick(Qt.Key_Escape), () => page.leave()]) {
                page.toStart()
                keys(Qt.Key_Right, Qt.Key_Right, Qt.Key_Return, Qt.Key_Up, Qt.Key_Return)
                compare(grown.count, 1)
                grown.clear()
                end()
                compare(at(), page.list[2].name)
            }
        }
        function test_aGameThatIsNotHereCanBeWishedFor() {
            apps.canAdd = true
            apps.here = ["net.hhoney.rota"]
            keys(Qt.Key_Right, Qt.Key_Right, Qt.Key_Return)
            const ids = page.list.map(one => one.id)
            verify(ids.includes("org.gottcode.CuteMaze"))
            verify(!ids.includes("net.hhoney.rota"))
            page.wish(Games.find("org.gottcode.CuteMaze"))
            compare(family.child.wishes.join(), "org.gottcode.CuteMaze")
            compare(apps.added.length, 0) // A child adds nothing.
            apps.canAdd = false
            verify(!page.list.some(one => one.game))
        }
        function test_aGameOnItsWayIsSeenButDoesNotOpen() {
            const maze = "org.gottcode.CuteMaze"
            apps.canAdd = true
            family.change({ apps: ["a", "b", maze] })
            verify(!page.list.some(one => one.id === maze)) // Taken off this device by a grown-up: it does not come back.
            apps.coming = { [maze]: "comes" }
            page.toStart()
            keys(Qt.Key_Right, Qt.Key_Right, Qt.Key_Return)
            compare(at(), "CuteMaze")
            compare([apps.started, apps.added.length].join(), ",0")
            apps.coming = { [maze]: "failed" }
            keys(Qt.Key_Return)
            compare(apps.added.join(), maze)
            // It is not wished for a second time, and nobody else sees it.
            verify(!page.wishable(apps.allowed).some(one => one.id === maze))
            family.change({ apps: ["a", "b"] })
            verify(!page.list.some(one => one.id === maze))
        }
        function test_aGrownUpGivesAGameAndTakesItAway() {
            const maze = Games.find("org.gottcode.CuteMaze"), line = () => settings.lines().find(one => one.label === "CuteMaze")
            apps.canAdd = true
            settings.open("c1", "apps")
            line().run()
            compare(line().about, "On its way")
            verify(settings.child.apps.includes(maze.id))
            compare(apps.added.length, 0) // Not before that is kept.
            settings.send()
            compare(apps.added.join(), maze.id)
            settings.send()
            compare(apps.added.length, 1)
            line().run()
            verify(!settings.child.apps.includes(maze.id))
            settings.send()
            compare(apps.givenUp.join(), maze.id)
            // One that could not be kept is not fetched, now or later.
            family.refuses = true
            line().run()
            settings.send()
            family.refuses = false
            settings.change({ name: "Lily" })
            settings.send()
            compare(apps.added.length, 1)
            // Not while another child waits for it.
            family.children = family.children.map(c => Object.assign({}, c, { apps: [maze.id] }))
            line().run()
            settings.send()
            compare(apps.givenUp.length, 1)
        }
        function test_aWishThatIsAllowedIsFetched() {
            const maze = Games.find("org.gottcode.CuteMaze")
            apps.canAdd = true
            family.change({ wishes: [maze.id], limits: { school: {}, free: {} } })
            settings.open("c1", "")
            settings.lines().find(one => one.label === "CuteMaze").run()
            settings.page.asked.choices[0].run()
            settings.send()
            compare(apps.added.join(), maze.id)
            // And after the PIN, on the child's own page.
            const said = []
            const game = Child.offers().find(app => app.id === "net.hhoney.rota")
            family.refuses = true
            Child.grant(family.child, game, trouble => said.push(trouble))
            compare(apps.added.length, 1)
            family.refuses = false
            Child.grant(family.child, game, trouble => said.push(trouble))
            compare(apps.added.join(), [maze.id, game.id].join())
            compare(said.join(), "Not now,")
            compare(family.child.apps.join(), ["a", "b", maze.id, game.id].join())
        }
        function test_whatARemovedChildLeavesBehindGoesToo() {
            const maze = "org.gottcode.CuteMaze"
            family.children = family.children.map(c => Object.assign({}, c, { apps: c.id === "c1" ? ["a", maze, "both"] : ["both"], limits: { school: {}, free: {} } }))
            settings.open("c1", "")
            const row = settings.lines().find(one => one.label === "Remove this profile")
            family.refuses = true
            row.run()
            settings.page.asked.choices[1].run()
            compare(apps.forgotten.length + apps.givenUp.length, 0) // The child is still there.
            family.refuses = false
            settings.open("c1", "")
            row.run()
            settings.page.asked.choices[1].run()
            compare(apps.forgotten.join(), "c1")
            compare(apps.givenUp.join(), ["a", maze].join())
        }
        function test_theBrowserIsGivenWithAQuestion() {
            top.all = [{ id: Child.browser, name: "Crumpet Browser" }]
            const press = () => { settings.page.asked = null; settings.lines().find(one => one.kind === "switch").run() }
            settings.open("c1", "apps")
            press()
            verify(settings.page.asked)
            verify(!settings.child.apps.includes(Child.browser))
            settings.page.asked.choices[1].run()
            verify(settings.child.apps.includes(Child.browser))
            press() // off again
            verify(!settings.page.asked && !settings.child.apps.includes(Child.browser))
            apps.lock = "settings"
            press()
            verify(settings.page.asked) // This lock still opens every website.
            apps.lock = "home"
            press()
            verify(!settings.page.asked && settings.child.apps.includes(Child.browser))
        }
        function test_aWishForTheBrowserAsksAsWell() {
            top.all = [{ id: Child.browser, name: "Crumpet Browser" }]
            family.change({ apps: [], wishes: [Child.browser], limits: { school: {}, free: {} } })
            settings.open("c1", "")
            settings.lines().find(one => one.label === "Crumpet Browser").run()
            const first = settings.page.asked
            first.choices[0].run()
            verify(settings.page.asked !== first)
            compare(settings.child.apps.length, 0)
            // After the PIN it is a child's own page, from which the lock cannot be opened.
            let asked = null, yes = 0, no = 0
            const careful = () => Child.careful(family.child, { id: Child.browser }, what => asked = what, () => ++yes, () => ++no)
            careful()
            compare(asked.choices.length, 2)
            compare([yes, no].join(), "0,0")
            asked.choices[0].run()
            asked.choices[1].run()
            asked.no()
            compare([yes, no].join(), "1,2")
            apps.lock = "home"
            careful()
            compare(yes, 2)
        }
        function test_aWebsiteWithATileIsTheWholeBrowser() {
            const site = { id: Child.browser + ".app-dogs", name: "Dogs", web: "own" }
            const give = () => { settings.page.asked = null; settings.lines().find(one => one.label === "Dogs").run() }
            top.all = [site]
            settings.open("c1", "apps")
            give()
            const asked = settings.page.asked
            verify(asked && asked.text.includes("other websites too"))
            verify(!settings.child.apps.includes(site.id))
            asked.choices[0].run()
            compare(apps.started, Child.browser) // That is where the lock is.
            asked.choices[1].run()
            verify(settings.child.apps.includes(site.id))
            // Also who may open the browser: that may be taken back later, and the tile stays.
            settings.reset()
            family.change({ apps: [Child.browser] })
            settings.open("c1", "apps")
            give()
            verify(settings.page.asked && !settings.child.apps.includes(site.id))
            settings.reset()
            family.change({ apps: [] })
            settings.open("c1", "apps")
            apps.lock = "home"
            give()
            verify(!settings.page.asked && settings.child.apps.includes(site.id))
            // One that Crumpet Market made for another browser: the lock is not in there.
            settings.reset()
            family.change({ apps: [] })
            settings.open("c1", "apps")
            top.all = [{ id: "crumpet-web-dogs", name: "Dogs", web: "other" }]
            give()
            compare(settings.page.asked.choices.length, 2)
            verify(!settings.page.asked.text.includes("lock") && !settings.child.apps.includes("crumpet-web-dogs"))
        }
        function test_settingsSayHowAWebsiteGetsATile() {
            const how = () => settings.lines().find(one => one.label === "Add a website with a tile of its own")
            settings.open("c1", "apps")
            verify(!how())
            apps.here = [Child.browser]
            how().run()
            compare(apps.started, Child.browser)
        }
        function test_aSheetSaysItWithDrawings() {
            const drawn = findChild(sheet, "drawn")
            sheet.ask({ title: "a", choices: [{ label: "b" }] })
            const without = drawn.parent.height
            verify(!drawn.visible)
            sheet.ask({ title: "a", signs: ["heart", "go", "grownup"], choices: [{ label: "b" }] })
            tryVerify(() => drawn.visible && drawn.width > 0)
            verify(drawn.parent.height > without)
            sheet.leave()
            // The next question is about something else.
            sheet.ask({ title: "a", choices: [{ label: "b" }] })
            tryVerify(() => !drawn.visible)
            sheet.leave()
        }
        function test_backLeadsHomeOnlyWhereAGameHasNoUseForIt() {
            compare(Games.all.filter(game => !Games.deaf(game.id)).map(game => game.name).join(), "DuckRun")
            compare([Games.deaf(""), Games.deaf(Child.browser)].join(), "false,false")
        }
        function test_aFilmFromAPhoneIsForAGrownUpToAllow() {
            apps.here = [Child.casting]
            compare(page.list.map(one => one.id).join(), ["a", "b", Child.casting, ""].join())
            keys(Qt.Key_Right, Qt.Key_Right, Qt.Key_Return)
            compare(at(), "A film from a phone")
            compare(phone.count, 1)
            compare([apps.started, family.asked.length, more.count].join(), ",0,0")
            keys(Qt.Key_Right, Qt.Key_Return)
            compare(page.part, "wishes")
            verify(!page.list.some(one => one.id === Child.casting)) // It is nothing to wish for.
            // On a page that is still empty there is only the plus.
            page.leave()
            apps.allowed = []
            compare(page.list.length, 1)
        }
        function test_aPhoneIsLentOnlyWithAYes() {
            let asked = null, no = 0
            const said = [], more = []
            const home = { ask: what => asked = what, lock: () => ++no, always: (child, next) => more.push(next) }
            Child.lend(family.child, home, trouble => said.push(trouble))
            compare(family.asked.length, 0)
            asked.no()
            asked.choices[2].run()
            compare([no, family.asked.length].join(), "2,0")
            family.refuses = true
            asked.choices[0].run()
            compare(said.join(), "Not now")
            compare(family.asked[0].do + family.asked[0].who + family.asked[0].on + family.asked[0].always, "lendc1trueundefined")
            verify(family.asked[0].other)
            // By now the child may have the remote: for good it takes the PIN again, and what it opened is over.
            no = 0
            asked.choices[1].run()
            compare([no, family.asked.length, more.length].join(), "1,1,1")
            more[0]()
            compare(family.asked[1].do + family.asked[1].who + family.asked[1].on + family.asked[1].always, "lendc1truetrue")
            verify(family.asked[1].other)
        }
        function test_theirOwnTabletNeedsNoPin() {
            let sheet = null, done = []
            const home = { open: () => done.push("open"), pin: next => done.push("pin"), ask: what => { done.push("ask"); sheet = what }, lock: () => done.push("lock"), say: trouble => { if (trouble) done.push(trouble) } }
            const film = rules => { done = []; sheet = null; Child.film(family.child, rules, home) }
            family.change({ own: true })
            film({ lent: null, phone: null, only: false })
            compare(done.join(), "open")
            compare(family.asked.length, 1)
            compare(family.asked[0].do + family.asked[0].who + family.asked[0].on + family.asked[0].always, "lendc1trueundefined")
            verify(!family.asked[0].other)
            // Pressed again, before or after it came: perhaps it is another that they want.
            film({ lent: "one", phone: null, only: true })
            compare(done.join(), "ask")
            sheet.choices[0].run()
            compare(done.join(), "ask,open")
            film({ lent: "one", phone: "192.0.2.7", only: true })
            sheet.choices[1].run()
            compare(done.join(), "ask,pin")
            // The network changed: it is looked for anew.
            film({ lent: "one", phone: "", only: true })
            compare([done.join(), family.asked.length].join(), "open,2")
            // A grown-up let in somebody else's phone since.
            film({ lent: "one", phone: "192.0.2.8", only: false })
            compare(sheet.choices.length, 3)
            sheet.choices[1].run()
            compare([done.join(), family.asked.length].join(), "ask,open,3")
            compare(family.asked[2].do + family.asked[2].always, "lendundefined")
            family.refuses = true
            film({ lent: null, phone: null, only: false })
            compare(done.join(), "Not now")
        }
        function test_aFilmCanWaitForTheNextVisit() {
            let sheet = null, done = []
            const home = { open: () => done.push("open"), pin: next => { done.push("pin"); next() }, always: (child, next) => { done.push("again"); next() }, ask: what => { sheet = what }, lock: () => done.push("lock"), say: trouble => { if (trouble) done.push(trouble) }, visit: () => 0 }
            const film = () => Child.film(family.child, Object.assign({ lent: null, phone: null, only: false }, family.rules), home)
            film()
            compare(done.length, 0) // no PIN yet
            compare(sheet.choices[1].label, "Ask later")
            sheet.choices[1].run()
            compare([family.child.wishes.join(), done.length].join(), Child.casting + ",0")
            film()
            sheet.choices[1].run()
            compare(family.child.wishes.length, 0)
            // With the PIN it is allowed, and is no wish any more, but only if that worked.
            for (const choice of [0, 1]) {
                family.change({ wishes: [Child.casting] })
                done = []
                film()
                sheet.choices[0].run()
                compare(done.join(), "pin")
                family.refuses = true
                sheet.choices[choice].run()
                const again = choice ? "lock,again," : ""
                compare([done.join(), family.child.wishes.length].join(), "pin," + again + "lock,Not now,1")
                compare(family.asked[family.asked.length - 1].do, "lend") // and nothing after it
                family.refuses = false
                sheet.choices[choice].run()
                compare(family.child.wishes.length, 0)
                compare(done.join(), "pin," + again + "lock,Not now," + again + "lock,open")
            }
            // The service would let go of the oldest wish without a word.
            const many = Array.from({ length: 12 }, (_, i) => "w" + i)
            top.all = many.map(id => ({ id: id, name: id }))
            apps.allowed = []
            family.change({ wishes: many })
            done = []
            film()
            sheet.choices[1].run()
            compare([done.length, family.child.wishes.length, family.child.wishes[0]].join(), "1,12,w0")
            // Rather of one for an app that is gone.
            family.change({ wishes: ["w0", "gone", ...many.slice(1, 11)] })
            film()
            sheet.choices[1].run()
            compare(family.child.wishes.join(), [...many.slice(0, 11), Child.casting].join())
            // Where nobody may wish, it is the PIN at once.
            family.rules = { may_wish: false }
            done = []
            film()
            compare(done.join(), "pin")
        }
        function test_theGrownUpSeesTheWishForAFilm() {
            const wishes = () => Child.wished(family.child).map(app => app.id).join()
            family.change({ wishes: [Child.casting, "d"], limits: { school: {}, free: {} } })
            compare(wishes(), "d") // nothing to cast with
            apps.here = [Child.casting]
            compare(wishes(), "d," + Child.casting)
            settings.open("c1", "")
            const line = settings.lines().find(one => one.label === "A film from a phone")
            line.run()
            // The service lends to the child who has the device, so nothing is allowed from here.
            verify(!settings.page.asked.choices[0].run)
            compare(family.asked.length, 0)
            settings.page.asked.choices[1].run()
            compare(wishes(), "d")
            family.rules = { may_wish: false }
            compare(wishes(), "")
            family.rules = { may_wish: true }
            compare(wishes(), "d")
            family.change({ wishes: [Child.casting], own: "2026-12-05" })
            compare(wishes(), "")
        }
        function test_aWishForAFilmIsNotThrownOut() {
            const many = Array.from({ length: 14 }, (_, i) => "w" + i)
            top.all = many.map(id => ({ id: id, name: id }))
            apps.allowed = []
            family.change({ wishes: [Child.casting, ...many.slice(0, 11)] })
            page.toStart()
            keys(Qt.Key_Return)
            page.wish(page.list[11])
            compare(trouble.count, 1)
            verify(family.child.wishes.includes(Child.casting))
        }
        function test_anAppIsPutAwayAndComesBackWithoutThePin() {
            const names = () => page.list.map(one => one.name).join()
            keys(Qt.Key_Right)
            compare(at(), "B")
            page.putAside(apps.allowed[1], true)
            compare(names(), "A,Another app")
            verify(at())
            compare(family.child.apps.join(), "a,b")
            settings.open("c1", "apps")
            compare(settings.lines().filter(one => (one.about || "").startsWith("Lily put it away")).map(one => one.label + one.value).join(), "Btrue")
            page.open("wishes")
            compare(at(), "B")
            keys(Qt.Key_Return)
            compare([page.part, grown.count, family.child.aside.length, family.child.wishes.length].join(), ",0,0,0")
            compare(names(), "A,B,Another app")
            tryCompare(page, "part", "")
            compare(at(), "B")
            // Also where nobody may wish: then there is only what is theirs.
            family.rules = { may_wish: false }
            page.putAside(apps.allowed[0], true)
            page.putAside(apps.allowed[1], true)
            compare(names(), "Another app")
            page.toStart()
            keys(Qt.Key_Return)
            compare([page.part, names(), grown.count].join("|"), "wishes|A,B|0")
            page.leave()
        }
        /// What is on the page, but for the names of apps.
        function says() { const all = []; const look = item => { if (item.visible && item.text) all.push(item.text); for (const one of item.children) look(one) }; look(page); return all.join("|") }
        /// A grown-up on the page of the child. `log` has what became of the PIN.
        function visit() {
            const v = { sheet: null, log: [], left: 0 }
            v.home = { open: () => v.log.push("open"), start: id => v.log.push(id), always: (child, next) => { v.log.push("again"); next() }, pin: next => { v.log.push("pin"); next() }, ask: what => { v.sheet = what; v.waits = what.patience || 0 }, lock: () => v.log.push("lock"), say: trouble => { if (trouble) v.log.push(trouble) }, visit: () => v.left }
            v.names = () => v.sheet.choices.map(one => one.label).join()
            v.press = label => { const s = v.sheet; v.sheet = null; s.choices.find(one => one.label === label).run() }
            return v
        }
        function test_oneVisitIsEnoughForAllWishes() {
            apps.here = [Child.casting]
            family.change({ wishes: ["d", Child.casting, "e"] })
            const v = visit()
            Child.offer(v.home, false)
            compare(v.names().split(",").slice(0, 3).join(), "D,E,A film from a phone")
            verify(v.sheet.choices.length > 3)
            v.press("D")
            compare(v.names(), "That is all,E,A film from a phone")
            compare(v.sheet.title, "What Lily also wishes for")
            v.press("E")
            compare([v.names(), v.log.length].join("|"), "That is all,A film from a phone|0")
            v.press("A film from a phone")
            compare(v.sheet.choices.length, 3)
            v.press("Allow it this time")
            compare([v.log.join(), family.child.apps.join(), family.child.wishes.length].join("|"), "lock,open|a,b,d,e|0")
        }
        function test_whoComesForTheFilmSeesTheOtherWishesFirst() {
            apps.here = [Child.casting]
            family.change({ wishes: ["d", Child.casting, "e"] })
            const v = visit(), film = () => { Child.film(family.child, { lent: null, phone: null, only: false, may_wish: true }, v.home); v.press("A grown-up is here") }
            film()
            compare([v.names(), v.waits].join("|"), "Go on to the film,D,E|120000")
            v.press("D")
            compare(v.names(), "Go on to the film,E")
            v.press("E")
            // Nothing else waits, so it is the film at once, and still with a yes.
            compare([v.names(), v.waits].join("|"), "Allow it this time,Always allow the same one,Not now|120000")
            v.sheet.no()
            compare(v.log.join(), "pin,lock")
            // The others can wait.
            family.change({ wishes: ["f"] })
            film()
            v.press("Go on to the film")
            v.press("Always allow the same one")
            compare(v.log.join(), "pin,lock,pin,lock,again,lock,open")
            compare(family.child.wishes.join(), "f")
        }
        function test_cartoonsHaveAPictureAndNoOtherWebsite() {
            const site = Games.sites[0]
            // Its entry says only the name, and the browser's picture.
            const entry = { id: site.id, name: "YouTube Kids", icon: "browser", ownPlayer: true, web: "" }
            top.all = [entry, ...top.few]
            page.open("wishes")
            compare([page.list[0].name, page.list[0].sign, page.list[0].icon].join(), "YouTube Kids," + site.sign + ",browser")
            keys(Qt.Key_Return)
            compare(family.child.wishes.join(), site.id)
            family.change({ wishes: [site.id, "d"] })
            const v = visit()
            Child.offer(v.home, false)
            verify(v.sheet.choices[0].about.includes("no other website") && v.sheet.choices[0].sign === site.sign)
            v.press("YouTube Kids")
            // Nothing is asked about websites, and nothing is fetched.
            compare([v.names(), v.waits, family.child.apps.includes(site.id), apps.added.length].join("|"), "Open it now,Later|120000|true|0")
            verify(!v.log.length)
            const together = v.sheet
            v.press("Later")
            compare(v.names(), "That is all,D")
            // Back, or two minutes without a press.
            together.no()
            compare(v.log.join(), "lock")
            v.log = []
            // A film that they came for is still there after it, and a refusal leads to no website.
            family.change({ apps: ["a"], wishes: [site.id] })
            Child.offer(v.home, false, true)
            v.press("YouTube Kids")
            v.press("Later")
            compare(v.sheet.title, "May a phone show something to Lily?")
            family.change({ apps: ["a"], wishes: [site.id] })
            Child.offer(v.home, false)
            family.refuses = true
            v.press("YouTube Kids")
            family.refuses = false
            compare([v.log.join(), v.sheet].join("|"), "lock,Not now|")
            v.log = []
            family.change({ apps: ["a"], wishes: [site.id] })
            Child.offer(v.home, true)
            v.press("YouTube Kids")
            v.press("Open it now")
            compare(v.log.join(), "lock," + site.id)
            // Somebody else may be there by now.
            family.change({ apps: ["a"], wishes: [site.id] })
            Child.offer(v.home, true)
            v.log = []
            const give = v.sheet.choices.find(one => one.label === "YouTube Kids")
            v.sheet = null
            v.left = 1
            give.run()
            compare([v.log.join(), v.sheet].join("|"), "lock|")
            apps.allowed = [entry]
            page.toStart()
            compare(page.list[0].sign, site.sign)
            settings.open("c1", "apps")
            const line = settings.lines().find(one => one.label === "YouTube Kids")
            compare(line.sign, site.sign)
            verify(line.about.includes("no other website"))
        }
        function test_downFromTheirPictureIsTheFirstTile() {
            apps.allowed = top.few
            page.toStart()
            keys(Qt.Key_Right, Qt.Key_Right)
            compare(at(), "C")
            keys(Qt.Key_Up)
            keys(Qt.Key_Left, Qt.Key_Left, Qt.Key_Down)
            compare(at(), "A")
            keys(Qt.Key_Right, Qt.Key_Up, Qt.Key_Down)
            compare(at(), "B") // back to where they were
        }
        function test_theWholeWebComesLast() {
            const site = Games.sites[0].id
            top.all = [{ id: Child.browser, name: "Crumpet Browser" }, { id: "z", name: "Z" }]
            apps.canAdd = true
            page.open("wishes")
            compare(page.list[0].id, "z")
            compare(page.list[page.list.length - 1].id, Child.browser)
            compare(Child.offers()[Child.offers().length - 1].id, Child.browser)
            // And who gives it hears of what is made for children, on the child's page and in Settings.
            top.all = [{ id: Child.browser, name: "Crumpet Browser" }, { id: site, name: "YouTube Kids" }]
            family.change({ wishes: [Child.browser], limits: { school: {}, free: {} } })
            const v = visit()
            Child.offer(v.home, true)
            v.press("Crumpet Browser")
            compare(v.names(), "Not the browser,Only YouTube Kids instead,Every website")
            v.press("Only YouTube Kids instead")
            compare(v.sheet.title, "Open YouTube Kids together now?")
            compare(family.child.apps.join(), "a,b," + site)
            compare(family.child.wishes.length, 0) // That was the answer to it.
            family.change({ apps: ["a"], wishes: [Child.browser] })
            settings.open("c1", "apps")
            settings.lines().find(one => one.label === "Crumpet Browser").run()
            settings.page.asked.choices.find(one => one.label === "Only YouTube Kids instead").run()
            compare(settings.child.apps.join(), "a," + site)
            // The wish is answered once that was kept.
            family.refuses = true
            settings.send()
            compare(family.child.wishes.length, 1)
            family.refuses = false
            // Nor if they thought better of it at once.
            settings.lines().find(one => one.label === "Crumpet Browser").run()
            settings.page.asked.choices.find(one => one.label === "Only YouTube Kids instead").run()
            settings.lines().find(one => one.label === "YouTube Kids").run()
            settings.send()
            compare(family.child.wishes.length, 1)
            settings.lines().find(one => one.label === "Crumpet Browser").run()
            const instead = settings.page.asked.choices.find(one => one.label === "Only YouTube Kids instead")
            verify(instead.about.includes("advertising") && instead.about.includes("together"))
            instead.run()
            settings.send()
            compare(family.child.wishes.length, 0)
            // Not for who has it already.
            settings.lines().find(one => one.label === "Crumpet Browser").run()
            verify(!settings.page.asked.choices.some(one => one.label.includes("instead")))
            // Nor for who has the whole web already, as it would not be "only". Such a tile comes last too.
            const tile = { id: "w", name: "W", web: "own" }
            top.all = [tile, ...top.all, { id: "z", name: "Z" }]
            family.change({ apps: ["w"] })
            settings.open("c1", "apps")
            settings.lines().find(one => one.label === "Crumpet Browser").run()
            verify(!settings.page.asked.choices.some(one => one.label.includes("instead")))
            compare(settings.lines().slice(1, 5).map(one => one.label).join(), "YouTube Kids,Z,W,Crumpet Browser")
            compare(Child.offers().slice(-2).map(app => app.id).join(), "w," + Child.browser)
        }
        function test_theRemoteIsOnWhatWasGiven() {
            apps.allowed = top.few.slice(0, 1)
            page.toStart()
            keys(Qt.Key_Right)
            compare(at(), "Another app")
            keys(Qt.Key_Return)
            page.leave()
            compare(at(), "Another app")
            apps.allowed = top.few.slice(0, 2)
            compare(at(), "B")
            // Where they are is not changed under them.
            keys(Qt.Key_Left)
            compare(at(), "A")
            apps.allowed = top.few
            compare(at(), "A")
            // A game is there twice: on its way, and then for good. The second time nobody just gave it.
            const maze = Games.all[2]
            page.toStart()
            for (let i = 0; i < 9 && at() !== "Another app"; i++) keys(Qt.Key_Right)
            family.change({ apps: [maze.id] })
            apps.add(maze.id)
            compare(at(), "CuteMaze")
            for (let i = 0; i < 9 && at() !== "Another app"; i++) keys(Qt.Key_Right)
            compare(at(), "Another app")
            apps.allowed = [...top.few, { id: maze.id, name: maze.name }]
            apps.coming = {}
            compare(at(), "Another app")
        }
        function test_aNewChildHasSomethingToStartWith() {
            const site = Games.sites[0].id, add = () => {
                settings.reset()
                family.children = []
                settings.page.type = what => what.done("Mia")
                settings.name(null)
                settings.page.asked.choices[0].run()
            }
            top.all = [{ id: "a", name: "A" }, { id: site, name: "YouTube Kids" }]
            apps.canAdd = true
            apps.here = ["org.gottcode.CuteMaze"]
            add()
            const asked = settings.page.asked
            compare(asked.title, "Something to start with for Mia?")
            compare(settings.child.apps.length, 0)
            compare(asked.signs.length, 4)
            for (const name of ["YouTube Kids", "Extreme Tux Racer", "advertising", "whoever opens it first"]) verify(asked.text.includes(name), name)
            asked.choices[0].run()
            compare(apps.added.length, 0) // Only once it was kept.
            settings.send()
            compare(family.child.apps.length, 4)
            verify(family.child.apps.includes(site) && !family.child.apps.includes("a"))
            compare(apps.added.length, 2) // The maze is here already.
            add()
            settings.page.asked.choices[1].run()
            compare([settings.part, family.child.apps.length].join(), "apps,0")
            // Not kept, nothing is fetched. Nor is anything given to a child whose page was left.
            apps.added = []
            add()
            family.refuses = true
            settings.page.asked.choices[0].run()
            settings.send()
            compare(apps.added.length, 0)
            family.refuses = false
            add()
            settings.reset()
            settings.page.asked.choices[0].run()
            compare(settings.draft, null)
            // What was to come for a child who is removed at once does not come with the next one's changes.
            add()
            settings.page.asked.choices[0].run()
            settings.refused = { app: top.few[0], by: site }
            verify(Object.keys(settings.wanted).length)
            settings.lines().find(one => one.label === "Remove this profile").run()
            settings.page.asked.choices[1].run()
            compare(Object.keys(settings.wanted).length, 0)
            compare(settings.refused, null)
            // Three are enough, also when all five are here.
            apps.here = Games.all.map(game => game.id)
            compare(Child.starters().length, 4)
            apps.here = []
            // An answer that comes late does not call anybody back from where they went.
            const late = away => {
                family.slow = true
                add()
                settings.page.asked = null
                away()
                family.late.forEach(say => say())
                family.slow = false; family.late = []
                return settings.page.asked
            }
            verify(late(() => {}))
            compare(settings.who, "new")
            verify(!late(() => settings.page.activeFocus = false)) // Typing, or at home.
            settings.page.activeFocus = true
            verify(!late(() => settings.page.section = "sound"))
            compare(settings.who, "")
            settings.page.section = "children"
            verify(!late(() => settings.part = "days"))
            compare(settings.part, "days")
            verify(!late(() => settings.who = "c2"))
            compare(settings.who, "c2")
            // Refused, there is no child to give anything to.
            family.refuses = true
            add()
            compare(settings.page.asked.title, "A picture for Mia")
            family.refuses = false
            // Where there is nothing of the kind, nothing is asked.
            top.all = []
            apps.canAdd = false
            apps.here = []
            add()
            compare(settings.page.asked.title, "A picture for Mia")
        }
        function test_theyComeBackToWhatWasOpened() {
            apps.allowed = top.few
            page.toStart()
            keys(Qt.Key_Right)
            compare(at(), "B")
            apps.starting = { id: "c" }
            apps.starting = {}
            compare(at(), "C")
            apps.starting = { id: "elsewhere" }
            apps.starting = {}
            compare(at(), "C")
        }
        function test_onlyWhatFollowsThePinClosesByItself() {
            const v = visit()
            Child.film(family.child, { lent: null, phone: null, only: false, may_wish: true }, v.home)
            compare(v.waits, 0) // they fetch somebody meanwhile
            Child.film(family.child, { lent: "one", phone: "192.0.2.7", only: false, may_wish: true }, v.home)
            compare(v.waits, 0)
            Child.ungrant(family.child, apps.allowed[0], v.home.ask, () => {}, () => {})
            compare(v.waits, 120000)
            // Which websites, on the way to the browser.
            top.all = [...top.few, { id: Child.browser, name: "Browser" }]
            family.change({ wishes: [Child.browser] })
            Child.offer(v.home, true)
            v.waits = 0
            v.press("Browser")
            compare([v.waits, v.sheet.title].join("|"), "120000|Which websites may Lily open?")
        }
        function test_everyWayOutOfAVisitLocks() {
            family.change({ wishes: ["d", "e"] })
            const v = visit()
            Child.offer(v.home, false)
            v.sheet.no()
            compare(v.log.join(), "lock")
            Child.offer(v.home, true)
            v.press("That is all")
            compare(v.log.join(), "lock,lock")
            // Refused.
            family.refuses = true
            Child.offer(v.home, true)
            v.press("D")
            compare([v.log.join(), v.sheet].join("|"), "lock,lock,lock,Not now|")
            family.refuses = false
            // They left before the answer was here, or somebody else has it by now.
            v.log = []
            Child.goOn(v.home, "c1", 7, "")
            Child.goOn(v.home, "c2", 0, "")
            compare([v.log.join(), v.sheet].join("|"), "lock,lock|")
            // Nothing more to wish for.
            family.change({ wishes: [] })
            Child.goOn(v.home, "c1", 0, "")
            family.change({ wishes: ["d"] })
            family.rules = { may_wish: false }
            Child.goOn(v.home, "c1", 0, "")
            compare([v.log.join(), v.sheet].join("|"), "lock,lock,lock,lock|")
            family.children = []
            Child.offer(v.home, false)
            compare(v.log.length, 5)
        }
        function test_aGrownUpIsToldWhereOthersComeFrom() {
            const v = visit(), all = Child.offers().map(app => app.id)
            apps.here = [Child.casting]
            Child.offer(v.home, false)
            verify(v.sheet.text.startsWith("To take one away"))
            family.change({ apps: all })
            Child.offer(v.home, false)
            compare(v.names(), "A film from a phone")
            verify(v.sheet.text.includes("Crumpet Market"))
            apps.here = []
            Child.offer(v.home, false)
            compare(v.names(), "All right")
        }
        function test_aListWithThePinClosesByItself() {
            let left = 0
            const ask = patience => sheet.ask({ title: "x", patience: patience, no: () => ++left, choices: [{ label: "a" }, { label: "b" }] })
            ask(300)
            tryVerify(() => left === 1)
            tryVerify(() => !sheet.visible)
            // Not one that somebody else opened since, nor one without.
            ask(300)
            ask(0)
            wait(600)
            compare(left, 1)
            // A press shows that somebody is there.
            ask(1500)
            for (let i = 0; i < 3; i++) { wait(900); keys(Qt.Key_Down) } // the last ones lead nowhere
            compare(left, 1)
            tryVerify(() => left === 2)
        }
        function test_whatThePageSaysWhenAllIsPutAway() {
            apps.here = [Child.casting]
            page.putAside(apps.allowed[0], true)
            verify(!says().includes("You put everything away"))
            page.putAside(apps.allowed[0], true)
            page.putAside(apps.allowed[1], true)
            tryVerify(() => says().includes("You put everything away"))
            page.open("wishes")
            tryVerify(() => says().includes("Get it back"))
            family.rules = { may_wish: false }
            tryVerify(() => says().includes("What you put away|For another app, a grown-up presses the lock."))
            page.leave()
            // With a phone that is allowed there is something to do all the same.
            family.change({ own: "2026-12-05" })
            compare(page.list.map(one => one.name).join(), "A film from a phone,Another app")
            family.change({ own: null })
            family.rules = { may_wish: true, lent: "one", phone: "192.0.2.7" }
            compare(page.list.length, 2)
            family.rules = { may_wish: true }
            // Gone from the TV meanwhile, there is nothing to get back.
            apps.allowed = []
            tryVerify(() => says().includes("There is nothing here yet"))
        }
        function test_theRemoteStaysBesideWhatWasPutAway() {
            apps.allowed = top.all.slice(0, 4)
            keys(Qt.Key_Right)
            compare(at(), "B")
            page.putAside(apps.allowed[1], true)
            tryVerify(() => at() === "C")
            page.putAside(apps.allowed[3], true)
            tryVerify(() => at() === "C")
            family.refuses = true
            page.putAside(apps.allowed[2], true)
            compare([trouble.count, page.list[1].name].join(), "1,C")
        }
        function test_theTileSaysThatTheyWishForAFilm() {
            apps.here = [Child.casting]
            verify(!says().includes("You wished for this"))
            family.change({ wishes: [Child.casting] })
            tryVerify(() => says().includes("You wished for this"))
            family.rules = { may_wish: false }
            tryVerify(() => !says().includes("You wished for this"))
        }
        function test_givenAgainAtOnceItIsThereAgain() {
            family.change({ aside: ["b"], limits: { school: {}, free: {} } })
            settings.open("c1", "apps")
            const b = () => settings.lines().find(one => one.label === "B")
            verify(b().about.startsWith("Lily put it away"))
            b().run()
            verify(!b().about.startsWith("Lily put it away"))
            b().run()
            compare(family.child.aside.length, 0)
        }
        function test_settingsEndWhatWasAllowedForGood() {
            const own = () => settings.lines().find(one => one.label === "Their own phone or tablet")
            family.change({ limits: { school: {}, free: {} } })
            settings.open("c1", "")
            verify(!own())
            family.change({ own: "2026-12-05" })
            verify(own().about.includes(new Date(2026, 11, 5).toLocaleDateString(Qt.locale(), Locale.ShortFormat)))
            own().run()
            verify(!settings.page.asked.choices[0].run)
            settings.page.asked.choices[1].run()
            compare(family.asked.length, 1)
            compare(family.asked[0].do + family.asked[0].who, "disownc1")
        }
        function test_theTileSaysThatTheirOwnIsAllowed() {
            const says = () => { const all = []; const look = item => { if (item.text) all.push(item.text); for (const one of item.children) look(one) }; look(page); return all.join() }
            apps.allowed = top.few.slice()
            apps.here = [Child.casting]
            wait(0)
            verify(!says().includes("Your own is allowed"))
            family.change({ own: "2026-12-05" })
            tryVerify(() => says().includes("Your own is allowed"))
        }
        function test_aGrownUpTakesAnAppAwayWhereTheChildIs() {
            let asked = null, no = 0
            const said = []
            const rota = { id: "net.hhoney.rota", name: "ROTA", removable: true }, take = app => Child.ungrant(family.child, app, what => asked = what, trouble => said.push(trouble), () => ++no)
            family.change({ apps: ["a", rota.id] })
            take(rota)
            compare(asked.choices.length, 3)
            asked.no(); asked.choices[0].run()
            compare([no, family.asked.length].join(), "2,0")
            asked.choices[1].run()
            compare([family.child.apps.join(), apps.removed.length, said.length].join("|"), "a|0|1")
            family.change({ apps: ["a", rota.id] })
            asked.choices[2].run()
            compare([family.child.apps.join(), apps.removed.join()].join("|"), "a|" + rota.id)
            // Refused, everything stays.
            family.change({ apps: ["a", rota.id] })
            family.refuses = true
            asked.choices[2].run()
            compare([family.child.apps.join(), apps.removed.length, said[2]].join("|"), "a,net.hhoney.rota|1|Not now")
            // Another child plays it too, or it is no such game, or not one that can be removed.
            family.children = [family.children[0], Object.assign({}, family.children[1], { apps: [rota.id] })]
            take(rota); compare(asked.choices.length, 2)
            family.children = [family.children[0], Object.assign({}, family.children[1], { apps: [] })]
            take({ id: "a", name: "A", removable: true }); compare(asked.choices.length, 2)
            take(Object.assign({}, rota, { removable: false })); compare(asked.choices.length, 2)
        }
        function test_settingsOfferToRemoveAGameThatNobodyPlays() {
            const rota = { id: "net.hhoney.rota", name: "ROTA", removable: true }
            family.change({ apps: ["a", rota.id] })
            settings.open("c1", "apps")
            settings.page.asked = null
            settings.take(rota)
            verify(!settings.page.asked.choices[0].run)
            compare(apps.removed.length, 0)
            settings.page.asked.choices[1].run()
            compare(apps.removed.join(), rota.id)
            settings.page.asked = null
            settings.take({ id: "a", name: "A", removable: true })
            compare(settings.page.asked, null)
            // One that is only on its way is given up instead.
            settings.take(Object.assign({ game: true }, rota))
            compare(settings.page.asked, null)
        }
        function test_aGameKeepsItsPicture() {
            apps.allowed = [{ id: "net.sourceforge.ExtremeTuxRacer", name: "Extreme Tux Racer", icon: "etr", colour: "#ff0000" }, top.few[0]]
            compare([page.list[0].sign, page.list[0].colour, page.list[1].sign].join(), "game-slide,#2f5f93,")
            // Also among the wishes, when it is on the device for somebody else.
            top.all = [...top.all, apps.allowed[0]]
            apps.allowed = [top.few[0]]
            page.open("wishes")
            compare(page.list.find(one => one.id === "net.sourceforge.ExtremeTuxRacer").sign, "game-slide")
            page.leave()
            verify(Child.known(Games.missing(0).concat(Object.assign({ game: true }, Games.all[0])).pop()).includes("remote"))
        }
        function test_theFilmTakesThePinAndEndsIt() {
            let sheet = null, then = null, done = []
            const home = { open: () => done.push("open"), pin: next => { done.push("pin"); then = next }, ask: what => { done.push("ask"); sheet = what },
                lock: () => done.push("lock"), visit: () => 0, say: trouble => { if (trouble) done.push(trouble) } }
            const film = rules => { done = []; sheet = then = null; Child.film(family.child, rules, home) }
            film({ lent: null, phone: null })
            compare(done.join(), "pin")
            compare(family.asked.length, 0)
            then()
            sheet.choices[0].run()
            compare(done.join(), "pin,ask,lock,open")
            film({ lent: null, phone: null })
            then()
            sheet.no()
            compare(done.join(), "pin,ask,lock")
            family.refuses = true
            film({ lent: null, phone: null })
            then()
            sheet.choices[0].run()
            compare(done.join(), "pin,ask,lock,Not now")
            family.refuses = false
            // Nobody was let in yet: the grown-up may still be on the way to the phone.
            film({ lent: "one", phone: null })
            compare(done.join(), "open")
            film({ lent: "one", phone: "192.0.2.7" })
            sheet.choices[0].run()
            compare(done.join(), "ask,open")
            film({ lent: "one", phone: "192.0.2.7" })
            sheet.choices[1].run()
            compare(done.join(), "ask,pin")
            // The network changed, and nobody is let in any more.
            film({ lent: "one", phone: "" })
            compare(done.join(), "pin")
        }
        function test_aWishIsAnsweredOnce() {
            keys(Qt.Key_Right, Qt.Key_Right, Qt.Key_Return)
            family.refuses = true
            keys(Qt.Key_Return)
            compare([wished.count, trouble.count].join(), "0,1")
            family.refuses = false
            keys(Qt.Key_Return)
            compare(wished.count, 1)
            compare(wished.signalArguments[0][0].id, "c")
            // Not for every heart, nor for one that is taken back.
            keys(Qt.Key_Return, Qt.Key_Right, Qt.Key_Return)
            compare(wished.count, 1)
            keys(Qt.Key_Escape, Qt.Key_Return, Qt.Key_Right, Qt.Key_Right, Qt.Key_Return)
            compare(wished.count, 2)
        }
        function test_aLongNameLeavesTheTimeReadable() {
            const time = findChild(page, "time"), under = findChild(page, "under")
            family.change({ left: 4500 })
            // How wide the row of buttons and the time are is known only once they are drawn.
            tryVerify(() => time.visible && !under.visible)
            family.change({ name: "Marie-Antoinette Wilhelmina Eleo" })
            tryVerify(() => !time.visible && under.visible)
            family.change({ left: null })
            tryVerify(() => !time.visible && !under.visible)
        }
        function test_soundIsWithinReach() {
            for (const mirrored of [false, true]) {
                place.rightToLeft = mirrored
                const [on, back] = mirrored ? [Qt.Key_Left, Qt.Key_Right] : [Qt.Key_Right, Qt.Key_Left]
                page.toStart()
                keys(Qt.Key_Up, on)
                compare(at(), "Sound")
                keys(on)
                compare(at(), "Somebody else")
                keys(back, Qt.Key_Return)
                compare(loud.count, mirrored ? 2 : 1)
                keys(back)
                compare(at(), "Lily")
            }
            place.rightToLeft = false
            // A device without sound has no such button.
            sound.works = false
            keys(Qt.Key_Right)
            compare(at(), "Somebody else")
            keys(Qt.Key_Left)
            compare(at(), "Lily")
            sound.works = true
        }
        function test_twelveWishesAreEnough() {
            const many = Array.from({ length: 14 }, (_, i) => "w" + i)
            top.all = many.map(id => ({ id: id, name: id }))
            apps.allowed = []
            // One for an app that is gone makes room, not the oldest that can be seen.
            family.change({ wishes: ["w0", "gone", ...many.slice(1, 11)] })
            page.toStart()
            keys(Qt.Key_Return)
            page.wish(page.list[11])
            compare(family.child.wishes, many.slice(0, 12))
            compare(trouble.count, 0)
            page.wish(page.list[12])
            compare(trouble.count, 1)
            compare(family.child.wishes.length, 12)
            page.wish(page.list[0])
            compare(family.child.wishes.length, 11)
        }
        function test_leavingWhereNothingIsOpenChangesNothing() {
            keys(Qt.Key_Right)
            page.leave()
            apps.allowed = [top.all[4], ...top.all.slice(0, 2)]
            compare(at(), "B")
        }
        function test_withoutWishesItIsForAGrownUp() {
            family.rules = { may_wish: false }
            keys(Qt.Key_Right, Qt.Key_Right, Qt.Key_Return)
            compare(grown.count, 1)
            family.rules = { may_wish: true }
            apps.allowed = top.all
            page.toStart()
            keys(Qt.Key_Down, Qt.Key_Down, Qt.Key_Right, Qt.Key_Right, Qt.Key_Return)
            compare(page.part, "")
            compare(grown.count, 2)
        }
        function test_theFaceIsForWhoeverPressesIt() {
            top.all = [{ id: "a", name: "A" }, { id: "b", name: "B", ownPlayer: true }, { id: Games.sites[0].id, name: "YouTube Kids", ownPlayer: true }]
            keys(Qt.Key_Up, Qt.Key_Return)
            compare(page.part, "")
            compare(mine.count, 1)
            const face = top.Window.window.activeFocusItem
            compare(face.Accessible.name, "Lily")
            compare(mine.signalArguments[0][0], true)
            const heard = [], home = { ask: what => sheet.ask(what), other: () => heard.push("other"), faces: () => heard.push("faces") }
            Child.me(family.child, home)
            compare(sheet.title, "Lily")
            compare(sheet.choices.map(one => one.label).join(), "Somebody else,Another picture")
            compare(sheet.choices[0].about, "Each child has saved games of their own.")
            sheet.choices[0].run()
            sheet.choices[1].run()
            compare(heard.join(), "other,faces")
            // Not said where it is true of nothing they have. Nor is a picture offered when all are taken.
            Child.me(Object.assign({}, family.child, { apps: ["a", Games.sites[0].id] }), Object.assign(home, { faces: null }))
            compare(sheet.choices.map(one => one.label + one.about).join(), "Somebody else")
            sheet.hide()
            // With all pictures taken they still get to somebody else.
            const all = Child.pictures.map((p, i) => ({ id: "c" + i, name: "N" + i, picture: p[0], apps: [], wishes: [], left: null }))
            family.children = all
            page.toStart()
            keys(Qt.Key_Up)
            compare(at(), "N0")
            keys(Qt.Key_Return)
            compare(mine.count, 2)
            compare(mine.signalArguments[1][0], false)
        }
        function test_theWholeWebIsNotForgotten() {
            const site = Games.sites[0].id, fire = { id: "org.mozilla.firefox", name: "Firefox", about: "A browser", browser: true }
            const web = () => settings.lines().find(one => one.label === "Every website is open")
            const names = () => settings.page.asked.choices.map(one => one.label).join()
            const press = label => settings.page.asked.choices.find(one => one.label === label).run()
            top.all = [{ id: "a", name: "A" }, { id: Child.browser, name: "Crumpet Browser" }, fire, { id: site, name: "YouTube Kids" }]
            family.change({ apps: ["a", site], limits: { school: {}, free: {} } })
            settings.open("c1", "")
            verify(!web())
            family.change({ apps: ["a", Child.browser] })
            verify(web().about.includes("Crumpet Browser"))
            web().run()
            compare(names(), "Leave it as it is,Set up the parental lock,Only YouTube Kids instead,Take it away")
            press("Set up the parental lock")
            compare(apps.started, Child.browser)
            press("Only YouTube Kids instead")
            compare(settings.child.apps.join(), "a," + site)
            settings.send()
            // Its lock settles it, but not for another browser, which knows nothing of that lock.
            family.change({ apps: ["a", site, Child.browser] })
            apps.lock = "home"
            verify(!web())
            family.change({ apps: ["a", site, Child.browser, fire.id] })
            verify(web().about.includes("Firefox") && !web().about.includes("Crumpet"))
            web().run()
            compare(names(), "Leave it as it is,Take it away")
            press("Take it away")
            compare(settings.child.apps.join(), ["a", site, Child.browser].join())
            settings.send()
            // All of them go, not only the first.
            apps.lock = ""
            family.change({ apps: [fire.id, "a", Child.browser] })
            web().run()
            press("Take it away")
            compare(settings.child.apps.join(), "a")
            settings.send()
            // The lock is a file, so its change is seen when they come back from the browser.
            family.change({ apps: [Child.browser] })
            shown.on = true
            verify(shown.web)
            windows.atHome = false
            apps.file.lock = "home"
            verify(shown.web)
            windows.atHome = true
            verify(!shown.web)
            shown.on = false
            apps.file.lock = ""
            apps.lock = "home"
            // Giving it asks as for ours.
            family.change({ apps: ["a"] })
            settings.open("c1", "apps")
            settings.lines().find(one => one.label === "Firefox").run()
            compare(names(), "Not this one,Only YouTube Kids instead,Every website")
            compare(settings.page.asked.text, "A browser. Every website opens in it.")
            family.change({ apps: ["a", fire.id] })
            apps.lock = ""
            settings.lines().find(one => one.label === "Crumpet Browser").run()
            verify(!names().includes("instead"))
        }
        function test_aLimitHoldsEveryDayUntilTheWeekendHasItsOwn() {
            const none = { minutes: null, from: null, until: null }
            family.change({ limits: { school: none, free: none } })
            settings.open("c1", "")
            const head = () => settings.lines().find(one => one.kind === "head").label
            const slider = (kind, name) => settings.lines().filter(one => one.label === name)[kind === "free" ? 1 : 0]
            verify(head().startsWith("Every day"))
            slider("free", "Time each day").change(1) // It is at its end.
            verify(head().startsWith("Every day"))
            for (let i = 0; i < 3; i++) slider("school", "Time each day").change(-1)
            slider("school", "Not after").change(-8)
            compare(settings.child.limits.free, settings.child.limits.school)
            verify(settings.child.limits.free.minutes > 0 && settings.child.limits.free.until === "20:00")
            // From here on each has its own.
            slider("free", "Time each day").change(1)
            compare(head(), "School days")
            const free = JSON.stringify(settings.child.limits.free)
            slider("school", "Time each day").change(-1)
            slider("school", "Not before").change(1)
            compare(JSON.stringify(settings.child.limits.free), free)
            // Also when one passes what the other has, now or when they look again.
            for (const again of [false, true]) {
                if (again) { settings.send(); settings.reset(); settings.open("c1", "") }
                family.change({ limits: { school: { minutes: 60, from: null, until: "19:00" }, free: { minutes: 120, from: null, until: "19:00" } } })
                if (again) settings.open("c1", "")
                settings.draft = null
                for (let i = 0; i < 5; i++) slider("school", "Time each day").change(1)
                verify(settings.child.limits.school.minutes > 120)
                compare(settings.child.limits.free.minutes, 120)
            }
            // What was not kept is not what they go by.
            family.change({ limits: { school: { minutes: 60, from: null, until: null }, free: { minutes: 75, from: null, until: null } } })
            settings.draft = null
            settings.open("c1", "")
            family.slow = family.refuses = true
            slider("free", "Time each day").change(-1)
            settings.send()
            settings.open("c1", "")
            verify(head().startsWith("Every day"))
            family.late.forEach(say => say("Not now"))
            family.slow = family.refuses = false; family.late = []
            compare(head(), "School days")
            // Refused while they press on, just as one passes the other.
            settings.draft = null
            settings.open("c1", "")
            family.slow = family.refuses = true
            slider("school", "Not before").change(1)
            settings.send()
            slider("school", "Not before").change(-1)
            slider("school", "Time each day").change(1)
            compare(settings.child.limits.school.minutes, settings.child.limits.free.minutes)
            family.late.forEach(say => say("Not now"))
            family.slow = family.refuses = false; family.late = []
            slider("school", "Time each day").change(1)
            compare(settings.child.limits.free.minutes, 75)
            // One hour that differs is enough to keep them apart.
            for (const one of ["from", "until"]) {
                settings.draft = null
                family.change({ limits: { school: none, free: Object.assign({}, none, { [one]: "12:00" }) } })
                settings.open("c1", "")
                compare(head(), "School days")
                slider("school", "Time each day").change(-1)
                compare(settings.child.limits.free.minutes, null)
            }
        }
        function test_aPictureOfTheirOwn() {
            const chosen = () => page.open("faces") // "Another picture", in the question that Child.me() asks
            page.mine.connect(chosen)
            keys(Qt.Key_Up, Qt.Key_Return)
            compare(page.part, "faces")
            compare(page.list.map(one => one.id).includes("owl"), false)
            compare(at(), page.list.find(one => one.id === "rabbit").name)
            keys(Qt.Key_Left, Qt.Key_Return)
            compare(page.part, "")
            compare(family.child.picture, "bear")
            verify(at() !== "A")
            keys(Qt.Key_Return)
            compare(page.part, "faces")
            keys(Qt.Key_Escape)
            // And back to the app they came from.
            keys(Qt.Key_Down)
            compare(at(), "A")
            page.mine.disconnect(chosen)
            // An only child is not asked who they are.
            page.toStart()
            family.children = family.children.slice(0, 1)
            keys(Qt.Key_Up)
            compare(at(), "Another picture")
            keys(Qt.Key_Return)
            compare(page.part, "faces")
            page.leave()
        }
        function test_whatIsSaidAnewLeavesTheRemoteWhereItIs() {
            keys(Qt.Key_Right, Qt.Key_Right, Qt.Key_Return, Qt.Key_Right, Qt.Key_Right)
            family.change({ left: 100 })
            compare(at(), "E")
            keys(Qt.Key_Escape)
            page.toStart()
            apps.allowed = [top.all[3], ...top.all.slice(0, 2)]
            compare(at(), "A")
            keys(Qt.Key_Right)
            apps.allowed = [top.all[4], ...top.all.slice(0, 2)]
            compare(at(), "B")
        }
        function test_whetherChangingPlacesNeedsThePin() {
            const none = { minutes: null, from: null, until: null }, hour = { minutes: 60, from: null, until: null }
            const asks = (limits, settled) => {
                family.children = limits.map((limit, i) => ({ id: "c" + i, name: "N" + i, apps: [], wishes: [], limits: { school: none, free: limit } }))
                family.rules = { swap_settled: settled }
                settings.page.asked = null
                settings.open("c0")
                verify(settings.back())
                return settings.page.asked !== null
            }
            verify(!asks([hour], false))
            verify(!asks([none, none], false))
            verify(!asks([none, hour], true))
            verify(asks([none, hour], false))
            // Who leaves it has chosen nothing.
            settings.page.asked.no()
            const last = family.asked[family.asked.length - 1]
            verify(last.swap_settled && last.ask_to_swap === undefined)
        }
        function test_aSheetIsLeftOnlyOnce() {
            let left = 0, ran = 0
            const open = () => sheet.ask({ title: "?", no: () => left++, choices: [{ label: "Yes", run: () => ran++ }] })
            open(); keys(Qt.Key_Return); sheet.leave()
            compare([left, ran].join(), "0,1")
            open(); sheet.leave(); sheet.leave()
            compare([left, ran].join(), "1,1")
        }
        function test_theTimeGoesOnUnderTheRemote() {
            apps.allowed = top.all.slice()
            apps.coming = { "net.hhoney.rota": "comes" }
            family.change({ apps: [...family.child.apps, "net.hhoney.rota"] })
            page.toStart()
            keys(Qt.Key_Down, Qt.Key_Right)
            const on = at(), tile = top.Window.activeFocusItem
            keyPress(Qt.Key_Return)
            family.change({ left: 4000 })
            apps.far = { "net.hhoney.rota": 45 }
            family.change({ left: 3999 })
            verify(top.Window.activeFocusItem === tile, "another tile is there")
            tryCompare(more, "count", 1, 1500)
            keyRelease(Qt.Key_Return)
            family.change({ left: 3998 })
            keys(Qt.Key_Menu)
            compare(more.count, 2)
            compare(at(), on)
            compare(Child.onItsWay("net.hhoney.rota"), "On its way: 45%")
            compare(Child.onItsWay("org.gottcode.CuteMaze"), "On its way")
        }
        function test_holdingOkOpensNothing() {
            keyPress(Qt.Key_Return)
            tryCompare(more, "count", 1)
            keyRelease(Qt.Key_Return)
            compare(apps.started, "")
            keys(Qt.Key_Return)
            compare(apps.started, "a")
        }
    }
}
