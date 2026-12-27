// Settings > Children: who they are, what they may open, and for how long. SettingsPage.qml shows
// lines() as it does those of its own sections.
import QtQuick

QtObject {
    id: pages
    property var page                  // the SettingsPage: ask(), type() and tell()
    signal wantsPin(var then)          // a new PIN is chosen, then `then` is run
    signal moved                       // another list of lines: the remote goes to its first
    property string who: ""            // the child whose page is open
    property string part: ""           // of that child: "apps" or "picture". Of all: "days"
    // What was just changed is here first. It is sent a moment later, as a slider changes often.
    property var draft: null
    property var wanted: ({})          // games that were switched on or off with it: fetched or given up once it is kept
    property var refused: null         // the `app` of a wish that something else was given for, `by`: answered once that is kept
    readonly property var child: draft && draft.id === who ? draft : family.children.find(c => c.id === who) || null
    readonly property var steps: [0, 15, 30, 45, 60, 75, 90, 105, 120, 150, 180, 240, 300, 360, null]
    readonly property var weekend: { const l = Qt.locale().weekDays.map(d => d || 7); return [1, 2, 3, 4, 5, 6, 7].filter(d => !l.includes(d)) }

    property Timer sending: Timer { interval: 400; onTriggered: pages.send() }
    function send() {
        sending.stop()
        const now = draft, games = wanted, answered = refused
        wanted = {}; refused = null
        if (now) family.ask({ do: "save", child: bare(now) }, trouble => {
            if (draft === now) draft = null
            // While a newer change waits, a slider may only be passing what the other days have.
            if (trouble) { if (!draft) together = !!child && alike(child.limits); page.tell(qsTr("That was not kept"), trouble); return }
            for (const id in games) games[id] ? apps.add(id) : noMore(now.id, id)
            if (answered && now.apps.includes(answered.by)) Child.settle(now, answered.app, () => {})
        })
    }
    function bare(child) { return { id: child.id, name: child.name, picture: child.picture, apps: child.apps, limits: child.limits } }
    function change(what) { draft = Object.assign({}, child, what); sending.restart() }
    // While both kinds of days have the same limits, those for school days are meant for all of them. A
    // grown-up who sets only what comes first would else leave the weekend open. It is looked at when the page
    // is opened: a slider that only passes what the other days have does not take them along.
    property bool together: false
    function alike(limits) { return ["minutes", "from", "until"].every(one => (limits.school[one] ?? null) === (limits.free[one] ?? null)) }
    function limit(kind, what) {
        const both = kind === "school" && together
        // Not by a press at the end of the slider.
        if (kind === "free" && Object.keys(what).some(one => (what[one] ?? null) !== (child.limits.free[one] ?? null))) together = false
        change({ limits: Object.assign({}, child.limits, ...(both ? ["school", "free"] : [kind]).map(one => ({ [one]: Object.assign({}, child.limits[one], what) }))) })
    }
    function reset() { if (draft) send(); who = part = "" }
    function back() {
        if (!part && !who) return false
        const limited = family.children.some(c => [c.id === who ? child : c].some(c => [c.limits.school, c.limits.free].some(l => l.minutes !== null || l.from || l.until)))
        const all = !part
        if (part) part = ""; else { if (draft) send(); who = "" }
        moved()
        if (all && limited && family.children.length > 1 && !family.rules.swap_settled) askToSwap()
        return true
    }
    /// Once, when it begins to matter.
    function askToSwap() {
        const set = on => () => family.ask({ do: "set", ask_to_swap: on }, say)
        page.ask({ title: qsTr("Ask for the PIN when children change places?"), text: qsTr("Otherwise %1 could open the home screen of %2 and use up the time there.").arg(family.children[0].name).arg(family.children[1].name), no: () => family.ask({ do: "set", swap_settled: true }), // Refused, it only comes again.
            choices: [{ label: qsTr("Ask for the PIN"), sign: "lock", run: set(true) }, { label: qsTr("Let them change freely"), sign: "people", run: set(false) }] })
    }
    function open(id, what) { who = id; part = what || ""; together = !!child && alike(child.limits); moved() }
    function say(trouble) { if (trouble) page.tell(qsTr("That did not work"), trouble) }

    // The lock is a file of the browser, and nobody says when it changes. Whoever set it there comes back from it.
    property int looks: 0
    property Connections returning: Connections { target: windows; function onAtHomeChanged() { if (windows.atHome) pages.looks++ } }
    function lines() { looks; return part === "apps" ? appLines() : part === "picture" ? pictureLines() : part === "days" ? dayLines() : child ? childLines() : allLines() }

    function add() {
        if (!family.hasPin) {
            page.ask({ title: qsTr("Children need a PIN"), text: qsTr("It keeps a child from leaving their home screen. This device then also asks for it before the system is changed or erased. If you forget it, the device may have to be erased."),
                choices: [{ label: qsTr("Choose a PIN"), sign: "lock", run: () => pages.wantsPin(() => name(null)) }, { label: qsTr("Not now"), sign: "close" }] })
        } else name(null)
    }
    function name(child) {
        page.type({ title: child ? qsTr("Another name for %1").arg(child.name) : qsTr("What is the child called?"), least: 1, finish: qsTr("Done"), capital: true, done: text => {
            if (child) { change({ name: text }); return }
            page.ask({ title: qsTr("A picture for %1").arg(text), text: qsTr("Children find themselves by it."), choices: Child.pictures.map(p => ({ label: p[1], sign: "face-" + p[0], run: () => {
                const free = { minutes: null, from: null, until: null }
                const first = !family.children.length
                family.ask({ do: "save", child: { name: text, picture: p[0], apps: [], limits: { school: free, free: free } } }, (trouble, answer) => {
                    if (trouble) { say(trouble); return }
                    if (first) family.ask({ do: "set", days_off: weekend })
                    // The answer can take seconds. Whoever went on meanwhile, to another page or to type, is not called back.
                    if (who || part || !page.activeFocus || page.section !== "children") return
                    open(answer.saved, "")
                    begin(answer.saved)
                })
            } })) })
        } })
    }
    /// A page without anything on it is no gift. One press is enough, and all of it can be changed.
    function begin(id) {
        const some = Child.starters(), games = some.filter(app => app.game && !apps.has(app.id))
        if (!some.length || !child) return
        page.ask({ title: qsTr("Something to start with for %1?").arg(child.name), signs: some.map(app => app.sign),
            text: Qt.locale().createSeparatedList(some.map(app => app.name)) + ". " + (games.length ? qsTr("The games are free, and are downloaded from Flathub.") + " " : "") + some.filter(app => app.site).map(app => qsTr("%1 has some advertising. Open it together the first time: whoever opens it first answers the questions for parents.").arg(app.name)).join(" "), choices: [
            { label: qsTr("Yes, these"), sign: "check", run: () => {
                if (who !== id || !child) return
                change({ apps: [...child.apps, ...some.map(app => app.id).filter(app => !child.apps.includes(app))] })
                wanted = Object.assign({}, wanted, ...games.map(app => ({ [app.id]: true })))
            } },
            { label: qsTr("Choose myself"), sign: "list", run: () => { if (who === id) open(id, "apps") } }] })
    }
    function allLines() {
        const lines = family.children.map(c => ({ kind: "go", label: c.name, sign: "face-" + c.picture, says: wishes(c).length ? qsTr("Wishes: %1").arg(wishes(c).length) : "",
            about: c.limits.school.minutes === null && c.limits.free.minutes === null ? qsTr("%1 today").arg(Child.minutes(Math.round(c.used / 60))) : qsTr("%1 today, %2 left").arg(Child.minutes(Math.round(c.used / 60))).arg(Child.lasts(c.left)),
            run: () => open(c.id) }))
        if (!lines.length) lines.push({ kind: "says", sign: "people", label: qsTr("A home screen of their own"), about: qsTr("With large pictures, only the apps you choose, and as much time as you allow. It all stays on this device.") })
        lines.push({ label: qsTr("Add a child"), sign: "plus", run: add })
        if (!family.children.length) return lines
        const rules = family.rules
        lines.push({ label: qsTr("Give the remote to a child"), sign: "people", run: () => page.givesAway() },
            { kind: "head", label: qsTr("For all of them") },
            { kind: "go", label: qsTr("Days off"), says: days(), run: () => { part = "days"; moved() } },
            { kind: "switch", label: qsTr("Ask who is watching"), about: qsTr("When this device or the TV is turned on. Otherwise your own home screen comes first."), value: rules.ask_first, run: () => family.ask({ do: "set", ask_first: !rules.ask_first }, say) },
            { kind: "switch", label: qsTr("Changing between children needs the PIN"), about: qsTr("Otherwise one child could use the time of another."), value: rules.ask_to_swap, run: () => family.ask({ do: "set", ask_to_swap: !rules.ask_to_swap }, say) },
            { kind: "switch", label: qsTr("Children can wish for apps"), about: qsTr("They see the name and picture of every app here that you could give them, and of a few free games from Flathub. You decide."), value: rules.may_wish, run: () => family.ask({ do: "set", may_wish: !rules.may_wish }, say) },
            { kind: "head", label: qsTr("Good to know") },
            { kind: "says", label: qsTr("What this does not do"), about: qsTr("It does not look at what is shown inside an app, and an app is signed in to the same accounts for everyone here. A game may keep one player for all of them. Apps for children often have a lock of their own.") })
        return lines
    }
    function days() { return Qt.locale().createSeparatedList((family.rules.days_off || []).map(d => Qt.locale().standaloneDayName(d % 7, Locale.ShortFormat))) || qsTr("None") }
    function dayLines() {
        const off = family.rules.days_off || []
        // From the first day of the week as this country has it.
        const first = Qt.locale().firstDayOfWeek || 7
        return [0, 1, 2, 3, 4, 5, 6].map(i => (first - 1 + i) % 7 + 1).map(d => ({ kind: "switch", label: Child.day(d), value: off.includes(d),
            run: () => family.ask({ do: "set", days_off: off.includes(d) ? off.filter(o => o !== d) : [...off, d] }, say) }))
    }
    /// The apps that this child asked for and could have.
    function wishes(c) { return Child.wished(c) }
    function answer(c, app) {
        const no = () => family.ask({ do: "wish", who: c.id, app: app.id, on: false }, say)
        // It needs the phone, on the page of the child.
        if (app.film) {
            page.ask({ title: qsTr("%1 for %2?").arg(app.name).arg(c.name), text: qsTr("Give the TV to %1, press “A film from a phone” there and enter the PIN. “Always allow the same one” saves you the next time.").arg(c.name), choices: [
                { label: qsTr("All right"), sign: "check" }, { label: qsTr("Not this one"), sign: "close", run: no }] })
            return
        }
        page.ask({ title: qsTr("%1 for %2?").arg(app.name).arg(c.name), icon: app.icon || "", text: Child.about(app, c), choices: [
            { label: qsTr("Allow it"), sign: "check", run: () => give(app) },
            { label: qsTr("Not this one"), sign: "close", run: no }] })
    }
    function childLines() {
        const c = child, lines = [
            { kind: "says", label: c.name, sign: "face-" + c.picture, about: c.left === null ? qsTr("%1 today").arg(Child.minutes(Math.round(c.used / 60))) : qsTr("%1 today, %2 left").arg(Child.minutes(Math.round(c.used / 60))).arg(Child.lasts(c.left)) },
            ...wishes(c).map(app => ({ kind: "go", label: app.name, icon: app.icon || "", sign: app.sign || "", about: qsTr("%1 wishes for this.").arg(c.name), run: () => answer(c, app) })),
            { kind: "go", label: qsTr("Apps"), sign: "open", about: c.apps.length ? "" : qsTr("None yet, so there is nothing to do."), says: String(c.apps.length), run: () => { part = "apps"; moved() } },
            ...web(c),
            { label: qsTr("More time today"), sign: "clock", about: c.more > 0 ? qsTr("%1 given").arg(Child.lasts(c.more)) : "", run: () => more(c) }]
        const times = (kind, title) => {
            const l = c.limits[kind], at = steps.findIndex(s => s === l.minutes), near = at < 0 ? steps.findIndex(s => s === null || s >= l.minutes) : at
            const from = l.from ? half(l.from) : 0, until = l.until ? half(l.until) : 48
            lines.push({ kind: "head", label: title },
                { kind: "slider", label: qsTr("Time each day"), value: near / (steps.length - 1) * 100, says: l.minutes === null ? qsTr("No limit") : l.minutes === 0 ? qsTr("None") : Child.minutes(l.minutes),
                  change: by => limit(kind, { minutes: steps[Math.max(0, Math.min(steps.length - 1, near + by))] }) },
                { kind: "slider", label: qsTr("Not before"), value: from / 47 * 100, says: l.from ? Child.clock(l.from) : qsTr("Any time"),
                  change: by => limit(kind, { from: text(Math.min(until - 1, morning(from + by, by))) }) },
                { kind: "slider", label: qsTr("Not after"), value: until / 48 * 100, says: l.until ? Child.clock(l.until) : qsTr("Any time"),
                  change: by => limit(kind, { until: text(Math.max(from + 1, Math.min(48, until + by))) }) })
        }
        times("school", together ? qsTr("Every day, until you change the days off below") : qsTr("School days"))
        times("free", qsTr("Days off (%1)").arg(days()))
        lines.push({ kind: "head", label: qsTr("This child") },
            { kind: "go", label: qsTr("Name"), says: c.name, run: () => name(c) },
            { kind: "go", label: qsTr("Picture"), says: (Child.pictures.find(p => p[0] === c.picture) || ["", ""])[1], run: () => { part = "picture"; moved() } },
            ...(c.own ? [{ label: qsTr("Their own phone or tablet"), sign: "phone", about: qsTr("Allowed on %1. It can show films here without the PIN, within the time above.").arg(new Date(c.own + "T12:00").toLocaleDateString(Qt.locale(), Locale.ShortFormat)), run: () => page.ask({ title: qsTr("Ask for the PIN again before it shows something?"), text: qsTr("You can allow it again from the home screen of %1.").arg(c.name),
                choices: [{ label: qsTr("Leave it as it is"), sign: "close" }, { label: qsTr("Ask for the PIN again"), sign: "lock", run: () => family.ask({ do: "disown", who: c.id }, say) }] }) }] : []),
            { label: qsTr("Remove this profile"), sign: "bin", danger: true, run: () => page.ask({ title: qsTr("Remove the profile of %1?").arg(c.name), text: qsTr("Their apps stay on this device. The choices you made here are gone, and what they saved in games."),
                choices: [{ label: qsTr("Leave it as it is") }, { label: qsTr("Remove it"), danger: true, run: () => { sending.stop(); draft = null; wanted = {}; refused = null; who = ""; moved(); family.ask({ do: "remove", who: c.id }, trouble => { if (!trouble) { apps.forget(c.id); c.apps.forEach(id => noMore(c.id, id)) } say(trouble) }) } }] }) })
        return lines
    }
    /// What was allowed once is easily forgotten, and nobody is asked for a PIN there.
    function web(c) {
        const through = Child.loose(c)
        if (!through.length) return []
        const without = more => change({ apps: [...child.apps.filter(id => !through.some(app => app.id === id)), ...more] })
        const names = Qt.locale().createSeparatedList(through.map(app => app.name))
        return [{ kind: "go", label: qsTr("Every website is open"), sign: "globe", about: qsTr("Through %1. On YouTube, videos for older people are then one press away.").arg(names), run: () => page.ask({
            title: qsTr("Which websites may %1 open?").arg(c.name), text: qsTr("Now all of them, through %1.").arg(names), choices: [
                { label: qsTr("Leave it as it is"), sign: "close" },
                // It holds for our own browser only.
                ...(through.some(app => !Child.elsewhere(app)) ? [{ label: qsTr("Set up the parental lock"), sign: "lock", about: qsTr("Opens Crumpet Browser. The lock is in its settings, and can keep it to the sites on its first page."), run: () => apps.start(Child.browser) }] : []),
                ...Child.small(c, site => without([site.id])),
                { label: qsTr("Take it away"), sign: "minus", about: names, run: () => without([]) }] }) }]
    }
    function half(clock) { const [h, m] = clock.split(":").map(Number); return h * 2 + (m >= 30 ? 1 : 0) }
    /// Nobody means the hours before 5, and ten presses on a remote to get past them are too many.
    function morning(halves, by) { return halves >= 10 ? halves : by > 0 ? 10 : 0 }
    /// Midnight, at either end, is no limit at all.
    function text(halves) { return halves <= 0 || halves >= 48 ? null : String(Math.floor(halves / 2)).padStart(2, "0") + (halves % 2 ? ":30" : ":00") }
    function more(c) {
        const give = minutes => () => family.ask({ do: "more", who: c.id, minutes: minutes }, say)
        page.ask({ title: qsTr("More time for %1").arg(c.name), text: qsTr("Only today, and also after the time you set for the evening."), choices: moreChoices(give, c.more > 0) })
    }
    function moreChoices(give, given) {
        return [...[15, 30, 60].map(m => ({ label: Child.minutes(m), sign: "clock", run: give(m) })), { label: qsTr("The rest of the day"), sign: "clock", run: give(1440) },
                ...(given ? [{ label: qsTr("Take back what was given"), sign: "minus", run: give(0) }] : [])]
    }
    function appLines() {
        const there = app => apps.forChildren().some(one => one.id === app.id)
        const line = app => ({ kind: "switch", label: app.name, icon: app.icon || "", sign: app.sign || "", value: child.apps.includes(app.id),
            about: there(app) && child.apps.includes(app.id) && (child.aside || []).includes(app.id) ? qsTr("%1 put it away. The plus on their page brings it back.").arg(child.name) : !app.game || !child.apps.includes(app.id) ? Child.about(app, child) : apps.coming[app.id] === "comes" || wanted[app.id] ? Child.onItsWay(app.id) : qsTr("It is not here. Turn this off and on to try again."),
            run: () => child.apps.includes(app.id) ? take(app) : give(app) })
        const lines = Child.widestLast(apps.forChildren().map(Games.site)).map(line), games = Games.missing(apps.coming)
        lines.unshift({ kind: "head", label: qsTr("What %1 may open").arg(child.name) })
        lines.push({ kind: "says", sign: "market", label: lines.length > 1 ? qsTr("Others come from Crumpet Market") : qsTr("There are no apps yet"), about: qsTr("Crumpet Market itself is for grown-ups, as it adds and removes apps.") })
        // One that a child finds by its picture, without having to spell it.
        if (apps.has(Child.browser)) lines.push({ sign: "globe", label: qsTr("Add a website with a tile of its own"), about: qsTr("Open the website in Crumpet Browser, and choose “Add this site as an app” in its menu. Then it is in this list."), run: () => apps.start(Child.browser) })
        if (games.length) lines.push({ kind: "head", label: qsTr("Free games that work with a remote") }, ...games.map(line))
        return lines
    }
    function give(app) {
        Child.careful(child, app, what => page.ask(what), () => {
            change({ apps: [...child.apps.filter(a => a !== app.id), app.id] })
            if (app.game) wanted = Object.assign({}, wanted, { [app.id]: true })
            // Turned off and on again at once, the service hears of no change.
            if ((child.aside || []).includes(app.id)) family.ask({ do: "aside", who: child.id, app: app.id, on: false }, say)
        }, null, () => apps.start(Child.browser), site => { give(site); refused = { app: app, by: site.id } })
    }
    function take(app) {
        change({ apps: child.apps.filter(a => a !== app.id) })
        if (app.game) wanted = Object.assign({}, wanted, { [app.id]: false })
        // It is somewhere in a long row on their own home screen, where nobody looks for it.
        else if (Child.leaves(app, child)) page.ask({ title: qsTr("Remove %1 from this TV too?").arg(app.name), icon: app.icon || "", text: qsTr("No other child here has it. What was saved in it stays."), choices: [
            { label: qsTr("Leave it here"), sign: "close" }, { label: qsTr("Remove it"), sign: "bin", danger: true, run: () => apps.uninstall(app.id) }] })
    }
    /// A game that is still on its way is not fetched when no other child waits for it.
    function noMore(who, app) { if (!family.children.some(c => c.id !== who && c.apps.includes(app))) apps.giveUp(app) }
    function pictureLines() {
        return Child.pictures.map(p => ({ kind: "choice", label: p[1], sign: "face-" + p[0], value: child.picture === p[0], run: () => { change({ picture: p[0] }); back() } }))
    }
}
