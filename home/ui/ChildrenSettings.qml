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
    readonly property var child: draft && draft.id === who ? draft : family.children.find(c => c.id === who) || null
    readonly property var pictures: [["fox", qsTr("Fox")], ["cat", qsTr("Cat")], ["bear", qsTr("Bear")], ["rabbit", qsTr("Rabbit")],
                                     ["owl", qsTr("Owl")], ["frog", qsTr("Frog")], ["penguin", qsTr("Penguin")], ["fish", qsTr("Fish")]]
    readonly property var steps: [0, 15, 30, 45, 60, 75, 90, 105, 120, 150, 180, 240, 300, 360, null]
    readonly property var weekend: { const l = Qt.locale().weekDays.map(d => d || 7); return [1, 2, 3, 4, 5, 6, 7].filter(d => !l.includes(d)) }

    property Timer sending: Timer { interval: 400; onTriggered: pages.send() }
    function send() {
        sending.stop()
        const now = draft
        if (now) family.ask({ do: "save", child: bare(now) }, trouble => { if (draft === now) draft = null; if (trouble) page.tell(qsTr("That was not kept"), trouble) })
    }
    function bare(child) { return { id: child.id, name: child.name, picture: child.picture, apps: child.apps, limits: child.limits } }
    function change(what) { draft = Object.assign({}, child, what); sending.restart() }
    function limit(kind, what) { change({ limits: Object.assign({}, child.limits, { [kind]: Object.assign({}, child.limits[kind], what) }) }) }
    function reset() { if (draft) send(); who = part = "" }
    function back() {
        if (part) part = ""; else if (who) { if (draft) send(); who = "" } else return false
        moved()
        return true
    }
    function open(child, what) { who = child; part = what || ""; moved() }
    function say(trouble) { if (trouble) page.tell(qsTr("That did not work"), trouble) }

    function lines() { return part === "apps" ? appLines() : part === "picture" ? pictureLines() : part === "days" ? dayLines() : child ? childLines() : allLines() }

    function add() {
        if (!family.hasPin) {
            page.ask({ title: qsTr("Children need a PIN"), text: qsTr("It keeps a child from leaving their home screen. This device then also asks for it before the system is changed or erased. If you forget it, only erasing the device allows a new one."),
                choices: [{ label: qsTr("Choose a PIN"), sign: "lock", run: () => pages.wantsPin(() => name(null)) }, { label: qsTr("Not now"), sign: "close" }] })
        } else name(null)
    }
    function name(child) {
        page.type({ title: child ? qsTr("Another name for %1").arg(child.name) : qsTr("What is the child called?"), least: 1, finish: qsTr("Done"), capital: true, done: text => {
            if (child) { change({ name: text }); return }
            page.ask({ title: qsTr("A picture for %1").arg(text), text: qsTr("Children find themselves by it."), choices: pictures.map(p => ({ label: p[1], sign: "face-" + p[0], run: () => {
                const free = { minutes: null, from: null, until: null }
                const first = !family.children.length
                family.ask({ do: "save", child: { name: text, picture: p[0], apps: [], limits: { school: free, free: free } } }, (trouble, answer) => {
                    if (trouble) { say(trouble); return }
                    if (first) family.ask({ do: "set", days_off: weekend })
                    open(answer.saved, "")
                })
            } })) })
        } })
    }
    function allLines() {
        const lines = family.children.map(c => ({ kind: "go", label: c.name, sign: "face-" + c.picture,
            about: c.limits.school.minutes === null && c.limits.free.minutes === null ? qsTr("%1 today").arg(Child.minutes(Math.round(c.used / 60))) : qsTr("%1 today, %2 left").arg(Child.minutes(Math.round(c.used / 60))).arg(Child.lasts(c.left)),
            run: () => open(c.id) }))
        if (!lines.length) lines.push({ kind: "says", sign: "people", label: qsTr("A home screen of their own"), about: qsTr("With large pictures, only the apps you choose, and as much time as you allow. It all stays on this device.") })
        lines.push({ label: qsTr("Add a child"), sign: "plus", run: add })
        if (!family.children.length) return lines
        const rules = family.rules
        lines.push({ label: qsTr("Give the remote to a child"), sign: "people", run: () => family.ask({ do: "be", who: null }, say) },
            { kind: "head", label: qsTr("For all of them") },
            { kind: "go", label: qsTr("Days off"), says: days(), run: () => { part = "days"; moved() } },
            { kind: "switch", label: qsTr("Ask who is watching"), about: qsTr("When this device or the TV is turned on. Otherwise your own home screen comes first."), value: rules.ask_first, run: () => family.ask({ do: "set", ask_first: !rules.ask_first }, say) },
            { kind: "switch", label: qsTr("Changing between children needs the PIN"), about: qsTr("Otherwise one child could use the time of another."), value: rules.ask_to_swap, run: () => family.ask({ do: "set", ask_to_swap: !rules.ask_to_swap }, say) },
            { kind: "head", label: qsTr("Good to know") },
            { kind: "says", label: qsTr("What this does not do"), about: qsTr("It does not look at what is shown inside an app, and an app is signed in to the same accounts for everyone here. Apps for children often have a lock of their own.") })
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
    function childLines() {
        const c = child, lines = [
            { kind: "says", label: c.name, sign: "face-" + c.picture, about: c.left === null ? qsTr("%1 today").arg(Child.minutes(Math.round(c.used / 60))) : qsTr("%1 today, %2 left").arg(Child.minutes(Math.round(c.used / 60))).arg(Child.lasts(c.left)) },
            { kind: "go", label: qsTr("Apps"), sign: "open", about: c.apps.length ? "" : qsTr("None yet, so there is nothing to do."), says: String(c.apps.length), run: () => { part = "apps"; moved() } },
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
        times("school", qsTr("School days"))
        times("free", qsTr("Days off (%1)").arg(days()))
        lines.push({ kind: "head", label: qsTr("This child") },
            { kind: "go", label: qsTr("Name"), says: c.name, run: () => name(c) },
            { kind: "go", label: qsTr("Picture"), says: (pictures.find(p => p[0] === c.picture) || ["", ""])[1], run: () => { part = "picture"; moved() } },
            { label: qsTr("Remove this profile"), sign: "delete", danger: true, run: () => page.ask({ title: qsTr("Remove the profile of %1?").arg(c.name), text: qsTr("Their apps stay on this device. The choices you made here are gone."),
                choices: [{ label: qsTr("Leave it as it is") }, { label: qsTr("Remove it"), danger: true, run: () => { sending.stop(); draft = null; who = ""; moved(); family.ask({ do: "remove", who: c.id }, say) } }] }) })
        return lines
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
        const lines = apps.forChildren().map(app => ({ kind: "switch", label: app.name, icon: app.icon, value: child.apps.includes(app.id),
            about: Child.about(app),
            run: () => change({ apps: child.apps.includes(app.id) ? child.apps.filter(a => a !== app.id) : [...child.apps, app.id] }) }))
        lines.unshift({ kind: "head", label: qsTr("What %1 may open").arg(child.name) })
        lines.push({ kind: "says", sign: "market", label: lines.length > 1 ? qsTr("Others come from Crumpet Market") : qsTr("There are no apps yet"), about: qsTr("Crumpet Market itself is for grown-ups, as it adds and removes apps.") })
        return lines
    }
    function pictureLines() {
        return pictures.map(p => ({ kind: "choice", label: p[1], sign: "face-" + p[0], value: child.picture === p[0], run: () => { change({ picture: p[0] }); back() } }))
    }
}
