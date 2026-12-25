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
        property var added: []
        property var givenUp: []
        property string lock: ""
        property var here: []
        function has(id) { return here.includes(id) }
        function add(id) { added = [...added, id]; coming = Object.assign({}, coming, { [id]: "comes" }) }
        function giveUp(id) { givenUp = [...givenUp, id]; const left = Object.assign({}, coming); delete left[id]; coming = left }
        property var forgotten: []
        function forget(child) { forgotten = [...forgotten, child] }
        function browserLock() { return lock }
        function leave() {}
    }
    QtObject {
        id: family
        property var children: []
        readonly property var child: children[0] || null
        property var rules: ({ may_wish: true })
        property var asked: []
        property bool refuses: false
        function ask(what, then) {
            asked = [...asked, what]
            if (refuses) { if (then) then("Not now"); return }
            if (what.do === "look") change({ picture: what.picture })
            if (what.do === "wish") change({ wishes: what.on ? [...child.wishes, what.app] : child.wishes.filter(id => id !== what.app) })
            if (what.do === "save") change({ apps: what.child.apps })
            if (then) then("")
        }
        function change(what) { children = [Object.assign({}, child, what), ...children.slice(1)] }
    }
    QtObject { id: windows; property var open: []; function windowOf(id) { return "" } function goTo(window) {} }
    QtObject { id: device; property string time: "7:00" }
    QtObject { id: place; property bool rightToLeft: false }
    ChildHome { id: page; anchors.fill: parent }
    ChildrenSettings { id: settings; page: QtObject { property var asked: null; function ask(what) { asked = what } function tell(title, text) {} } }
    Sheet { id: sheet }
    SignalSpy { id: grown; target: page; signalName: "wantsApp" }
    SignalSpy { id: trouble; target: page; signalName: "trouble" }
    SignalSpy { id: tells; target: page; signalName: "tells" }
    SignalSpy { id: more; target: page; signalName: "more" }

    TestCase {
        name: "Child"
        when: windowShown
        function initTestCase() { Child.here = Games.here = apps; Child.all = family }
        function cleanupTestCase() { Child.here = Games.here = Child.all = null }
        function init() {
            top.all = top.few
            family.rules = { may_wish: true }
            family.children = [{ id: "c1", name: "Lily", picture: "rabbit", apps: ["a", "b"], wishes: [], left: null }, { id: "c2", name: "Noah", picture: "owl", apps: [], wishes: [], left: null }]
            family.asked = []
            family.refuses = false
            settings.wanted = {}; settings.draft = null
            apps.allowed = top.all.slice(0, 2)
            apps.started = ""
            apps.canAdd = false
            apps.coming = {}
            apps.added = []; apps.givenUp = []; apps.forgotten = []; apps.here = []
            apps.lock = ""
            settings.reset()
            page.toStart()
            grown.clear(); more.clear(); trouble.clear(); tells.clear()
        }
        /// What the remote is on. It has to be something that is seen.
        function at() {
            const one = top.Window.activeFocusItem
            verify(one && one.visible && one.spoken, "the remote is on nothing")
            return one.spoken[0]
        }
        function keys(...all) { for (const key of all) keyClick(key) }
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
        function test_aFilmFromAPhoneIsExplained() {
            apps.here = ["io.github.oncrumpet.cast"]
            keys(Qt.Key_Right, Qt.Key_Right, Qt.Key_Return)
            keys(Qt.Key_Down, Qt.Key_Right)
            compare(at(), "A film from a phone")
            keys(Qt.Key_Return)
            compare(tells.count, 1)
            compare(family.child.wishes.length, 0)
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
        function test_aPictureOfTheirOwn() {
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
