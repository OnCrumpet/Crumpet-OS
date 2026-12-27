// Words about a child and their time, the same on every page.
pragma Singleton
import QtQuick

QtObject {
    // A test puts others in their place.
    property var here: typeof apps === "undefined" ? null : apps
    property var all: typeof family === "undefined" ? null : family
    readonly property var pictures: [["fox", qsTr("Fox")], ["cat", qsTr("Cat")], ["bear", qsTr("Bear")], ["rabbit", qsTr("Rabbit")],
                                     ["owl", qsTr("Owl")], ["frog", qsTr("Frog")], ["penguin", qsTr("Penguin")], ["fish", qsTr("Fish")]]
    /// Of seconds that are left, or null.
    function lasts(seconds) {
        if (seconds === null || seconds === undefined) return qsTr("No limit")
        return minutes(Math.ceil(seconds / 60))
    }
    function minutes(all) {
        const hours = Math.floor(all / 60), rest = all % 60
        return !hours ? qsTr("%1 min").arg(rest) : !rest ? qsTr("%1 h").arg(hours) : qsTr("%1 h %2 min").arg(hours).arg(rest)
    }
    /// "07:00" as this person writes it.
    function clock(text) {
        if (!text) return ""
        const [h, m] = text.split(":").map(Number)
        const usual = Qt.locale().timeFormat(Locale.ShortFormat), half = device.halfDays
        return new Date(2000, 0, 1, h, m).toLocaleTimeString(Qt.locale(), /ap/i.test(usual) === half ? usual : half ? "h:mm AP" : "HH:mm")
    }
    /// The day of the week, 1 for Monday, as everywhere in the service.
    function day(number) { return Qt.locale().standaloneDayName(number % 7, Locale.LongFormat) }
    function again(child) {
        const next = child.again
        if (!next) return ""
        // "7:00 a.m." ends in a dot already, where it is written so.
        const once = text => text.replace("..", ".")
        const at = clock(next.from)
        if (next.days === 0) return once(qsTr("It opens at %1.").arg(at))
        if (next.days === 1) return at ? once(qsTr("It opens again tomorrow at %1.").arg(at)) : qsTr("It opens again tomorrow.")
        const then = new Date(); then.setDate(then.getDate() + next.days)
        const name = day(then.getDay() || 7)
        return at ? once(qsTr("It opens again on %1 at %2.").arg(name).arg(at)) : qsTr("It opens again on %1.").arg(name)
    }
    /// What a grown-up should know of an app before this child gets it, or keeps it.
    function about(app, child) {
        const others = all.children.filter(c => c.id !== child.id && c.apps.includes(app.id)).map(c => c.name)
        const shared = others.length && !app.game && !app.ownPlayer && !app.id.startsWith("io.github.oncrumpet.") ? qsTr("%1 can open it too. A game may keep one player for all of them.").arg(Qt.locale().createSeparatedList(others)) : ""
        return [known(app), shared].filter(text => text).map(text => /[.!?。।؟]$/.test(text) || !shared ? text : text + ".").join(" ")
    }
    readonly property string browser: "io.github.oncrumpet.browser"
    /// Every app and game that a child could be given.
    function offers() { return widestLast([...here.forChildren().map(Games.site), ...Games.missing()]) }
    /// What leads everywhere is not the first thing that a child should see, or a grown-up give.
    function widestLast(list) { return [...list.filter(app => !everywhere(app)), ...list.filter(everywhere)] }
    /// A browser, or one website on a tile of its own, which is the whole browser too.
    function everywhere(app) { return app.id === browser || !!app.web || !!app.browser }
    /// Whether our own browser's parental lock says nothing about it.
    function elsewhere(app) { return app.web === "other" || !!app.browser }
    /// What this child has and can reach every website with.
    function loose(child) { return here.forChildren().filter(app => child.apps.includes(app.id) && everywhere(app) && (elsewhere(app) || here.browserLock() !== "home")) }
    /// The websites for children that this child does not have, as choices in place of a browser.
    function small(child, run) {
        return offers().filter(one => one.site && !child.apps.includes(one.id)).map(one => ({ label: qsTr("Only %1 instead").arg(one.name), sign: one.sign, about: qsTr("For small children, without the rest of the web. It has some advertising. Open it together the first time."), run: () => run(one) }))
    }
    /// Whether what is saved in it is this child's own. A website for children only keeps a parent's answers.
    function saves(app) { return !!app.ownPlayer && !Games.site(app).site }
    /// Their own picture was pressed: it says whose page this is, so who is somebody else presses it too.
    function me(child, home) {
        home.ask({ title: child.name, signs: ["face-" + child.picture], choices: [
            { label: qsTr("Somebody else"), sign: "people", about: here.forChildren().some(app => child.apps.includes(app.id) && saves(app)) ? qsTr("Each child has saved games of their own.") : "", run: home.other },
            ...(home.faces ? [{ label: qsTr("Another picture"), sign: "face-" + child.picture, run: home.faces }] : [])] })
    }
    /// One press for a page that is not empty: what is made for children, and the games that are the simplest.
    function starters() {
        const games = Games.all.slice(0, 3).filter(game => here.has(game.id)).map(Games.drawn)
        return [...here.forChildren().map(Games.site).filter(app => app.site), ...games, ...Games.missing().filter(game => Games.all.slice(0, 3).some(one => one.id === game.id))]
    }
    /// Lets the child open it. What is not here yet is fetched once that was kept.
    function grant(child, app, then) {
        const { id, name, picture, limits } = child
        all.ask({ do: "save", child: { id, name, picture, limits, apps: [...child.apps, app.id] } }, trouble => {
            if (!trouble && app.game) here.add(app.id)
            then(trouble)
        })
    }
    /// While the PIN holds, no question stays open for long: whoever entered it may have put the remote down.
    function held(ask) { return what => ask(Object.assign({}, what, { patience: 120000 })) }
    /// Takes an app away from the child again, once a grown-up has entered the PIN. A game that nobody else
    /// plays can go from the device with it.
    function ungrant(child, app, ask, then, no) {
        const { id, name, picture, limits } = child
        const take = gone => () => all.ask({ do: "save", child: { id, name, picture, limits, apps: child.apps.filter(one => one !== app.id) } }, trouble => {
            if (!trouble && gone) here.uninstall(app.id)
            then(trouble)
        })
        held(ask)({ title: qsTr("Take %1 away from %2?").arg(app.name).arg(name), icon: app.icon || "", text: qsTr("It can be given again with the plus."), no: no, choices: [
            { label: qsTr("Leave it as it is"), sign: "close", run: no },
            { label: qsTr("Take it away"), sign: "minus", about: qsTr("It stays on this TV."), run: take(false) },
            ...(leaves(app, child) ? [{ label: qsTr("Remove it from this TV too"), sign: "bin", danger: true, about: qsTr("What was saved in it stays."), run: take(true) }] : [])] })
    }
    /// Whether it is a free game that is only here for this child.
    function leaves(app, child) { return !!Games.find(app.id) && !!app.removable && !all.children.some(c => c.id !== child.id && c.apps.includes(app.id)) }
    readonly property string casting: "io.github.oncrumpet.cast"
    /// A film from their own phone, as something to wish for. It is no app that could be given.
    function filmWish(child) { return here.has(casting) && !child.own ? [{ id: casting, name: qsTr("A film from a phone"), sign: "phone", film: true, about: qsTr("From their own tablet, for example. You allow it for this time or for good, and stay until the film runs.") }] : [] }
    /// What this child wished for and could have. The film comes last, as the grown-up goes on to its page.
    function wished(child) { return !all.rules.may_wish ? [] : [...offers().filter(app => !child.apps.includes(app.id)), ...filmWish(child)].filter(app => child.wishes.includes(app.id)) }
    /// Wishes for an app, or does so no more. `then` hears what was in the way, or nothing.
    function wish(child, app, then) {
        const on = !child.wishes.includes(app)
        const send = () => all.ask({ do: "wish", who: child.id, app: app, on: on }, then)
        if (!on || child.wishes.length < 12) { send(); return }
        // The service would let go of the oldest: rather of one for an app that is gone.
        const can = [casting, ...offers().map(one => one.id)], gone = child.wishes.find(id => !can.includes(id))
        if (gone) all.ask({ do: "wish", who: child.id, app: gone, on: false }, why => { if (why) then(why); else send() })
        else then(qsTr("Those are enough wishes for now."))
    }
    /// A wish that a grown-up answered with something else. If that fails, the wish only stays.
    function settle(child, app, then) {
        if (child.wishes.includes(app.id)) all.ask({ do: "wish", who: child.id, app: app.id, on: false }, then); else then()
    }
    /// What a grown-up can give this child, once they have entered the PIN on their page: everything, or
    /// `again` only the other wishes, as whoever has the remote by then may be the child. With `film` they came
    /// for that, and go on to it from here. Every way out locks.
    function offer(home, again, film) {
        const child = all.child
        if (!child) { home.lock(); return }
        const { id, name } = child, since = home.visit(), ask = held(home.ask)
        const wishes = wished(child), is = app => wishes.some(one => one.id === app.id)
        const more = [...wishes, ...(again ? [] : [...filmWish(child), ...offers().filter(app => !child.apps.includes(app.id))].filter(app => !is(app)))].filter(app => !film || !app.film)
        const toFilm = () => lend(child, home, trouble => { home.lock(); home.say(trouble); if (!trouble) home.open() })
        if (film && !more.length) { toFilm(); return }
        const given = (app, trouble) => app.site && !trouble ? together(home, child, app, since, () => goOn(home, id, since, trouble, film)) : goOn(home, id, since, trouble, film)
        // `refused` is what they wished for and get `app` instead of. That wish is answered.
        const give = (app, refused) => () => careful(child, app, ask, () => grant(child, app, trouble => trouble || !refused ? given(app, trouble) : settle(child, refused, () => given(app, ""))), home.lock, null, site => give(site, app)())
        const first = film ? [{ label: qsTr("Go on to the film"), sign: "phone", run: toFilm }] : again ? [{ label: qsTr("That is all"), sign: "check", run: home.lock }] : []
        ask({ title: (again ? qsTr("What %1 also wishes for") : qsTr("Another app for %1")).arg(name), no: home.lock,
            text: more.some(app => !app.film) ? qsTr("To take one away again, hold OK on it.") : again ? "" : qsTr("Every app on this device is here already. Others come from Crumpet Market, on your own home screen."),
            choices: more.length ? [...first, ...more.map(app => ({ label: app.name, icon: app.icon || "", sign: app.sign || "", about: (is(app) ? qsTr("%1 wishes for this.").arg(name) + " " : "") + about(app, child), run: app.film ? toFilm : give(app) }))]
                : [{ label: qsTr("All right"), run: home.lock }] })
    }
    /// A website for children asks a parent something the first time, and the parent is here now.
    function together(home, child, app, since, later) {
        if (since !== home.visit()) { home.lock(); return }
        held(home.ask)({ title: qsTr("Open %1 together now?").arg(app.name), signs: [app.sign], no: home.lock,
            text: qsTr("The first time, it asks a parent a few questions, such as your year of birth and how old %1 is. After that it opens by itself. No account is needed: choose “Skip” there.").arg(child.name), choices: [
            { label: qsTr("Open it now"), sign: "open", run: () => { home.lock(); home.start(app.id) } },
            { label: qsTr("Later"), sign: "clock", about: qsTr("Whoever opens it first gives the answers."), run: later }] })
    }
    /// One PIN is enough for all that they wished for, unless somebody left meanwhile.
    function goOn(home, id, since, trouble, film) {
        const next = all.child
        if (!trouble && since === home.visit() && next && next.id === id && (film || wished(next).length)) offer(home, true, film)
        else { home.lock(); home.say(trouble) }
    }
    /// Lets one phone show something to this child, once a grown-up who has entered the PIN says yes.
    /// `then` hears what was in the way, or nothing. For good it takes the PIN again: by now the child may
    /// have the remote, and would be the one who chooses.
    function lend(child, home, then) {
        const done = trouble => {
            if (!trouble && child.wishes.includes(casting)) all.ask({ do: "wish", who: child.id, app: casting, on: false }, () => {})
            then(trouble)
        }
        held(home.ask)({ title: qsTr("May a phone show something to %1?").arg(child.name), text: qsTr("The first phone, tablet or computer that you allow on the next page can show anything on it, and no other can. It ends when somebody else goes on, the time is over, or after four hours."), no: home.lock,
            choices: [{ label: qsTr("Allow it this time"), sign: "check", run: () => all.ask({ do: "lend", who: child.id, on: true, other: true }, done) },
                { label: qsTr("Always allow the same one"), sign: "lock", about: qsTr("Asks for the PIN once more. For their own tablet: %1 can then go on with it without the PIN, within their time. You can end that in Settings. Behind a Wi-Fi repeater, other phones there may count as the same one.").arg(child.name), run: () => { home.lock(); home.always(child, () => all.ask({ do: "lend", who: child.id, on: true, always: true, other: true }, done)) } },
                { label: qsTr("Not now"), sign: "close", run: home.lock }] })
    }
    /// "A film from a phone": one phone, for as long as this child stays. Casting is opened again meanwhile
    /// without the PIN, which only another phone needs.
    function film(child, rules, home) {
        const allow = () => home.pin(() => offer(home, true, true))
        const own = () => all.ask({ do: "lend", who: child.id, on: true }, trouble => { home.say(trouble); if (!trouble) home.open() })
        if (rules.lent && rules.phone == null && !rules.only) home.open()
        // The one that is always allowed. Pressed once more, it may be another that they want.
        else if (child.own && (!rules.lent || rules.phone === "")) own()
        else if (rules.lent && (rules.phone || rules.only)) home.ask({ title: qsTr("A phone is allowed already"), text: qsTr("What it sends still shows here. For another phone, a grown-up enters the PIN again."),
            choices: [{ label: qsTr("Go on with it"), sign: "check", run: home.open }, ...(child.own && !rules.only ? [{ label: qsTr("My own phone or tablet"), sign: "phone", run: own }] : []), { label: qsTr("Another phone"), sign: "phone", run: allow }] })
        // Nobody has to fetch a grown-up for each thing: one visit is enough for all that waits.
        else if (rules.may_wish) {
            const waits = child.wishes.includes(casting)
            home.ask({ signs: ["phone", "go", "grownup"], title: qsTr("A film from a phone"), text: waits ? qsTr("You wished for this. A grown-up sees it after the PIN.") : qsTr("A grown-up enters the PIN for it. Is one with you now?"), choices: [
                { label: qsTr("A grown-up is here"), sign: "grownup", run: allow },
                { label: waits ? qsTr("Do not wish for it any more") : qsTr("Ask later"), sign: waits ? "close" : "heart", about: waits ? "" : qsTr("They see it the next time they use this TV."), run: () => wish(child, casting, home.say) }] })
        } else allow()
    }
    /// Asks about the websites first, wherever a child is given the browser, unless its lock settles that.
    /// `yes` gives it. `open` leads to the lock, where that can be opened. `instead` gives a website for children.
    function careful(child, app, ask, yes, no, open, instead) {
        const other = elsewhere(app) // The lock is not there.
        if (!everywhere(app) || !other && here.browserLock() === "home") { yes(); return }
        const web = here.forChildren().some(one => everywhere(one) && child.apps.includes(one.id)) // Then it would not be "only".
        const only = web ? [] : small(child, instead)
        const every = { label: qsTr("Every website"), sign: "globe", run: yes }, none = { label: app.id !== browser ? qsTr("Not this one") : qsTr("Not the browser"), sign: "close", run: no }
        ask({ title: qsTr("Which websites may %1 open?").arg(child.name), text: other ? known(app) : (app.web ? known(app) + " " : "") + qsTr("Without the parental lock of Crumpet Browser: all of them, and YouTube without an account. You find it there in the settings. It asks for a PIN of its own.") + " " + qsTr("On YouTube, videos for older people are then one press away."), icon: app.icon, no: no,
            choices: open && !other ? [{ label: qsTr("Set up the lock first"), sign: "lock", about: qsTr("Opens Crumpet Browser. Come back here afterwards."), run: open }, ...only, every, none] : [none, ...only, every] })
    }
    /// "On its way", and how much of it is here already.
    function onItsWay(id) { const far = here.far[id]; return far === undefined ? qsTr("On its way") : qsTr("On its way: %1%").arg(far) }
    function known(app) {
        if (app.game) return [app.about, app.pad, qsTr("It is free, and is downloaded from Flathub.")].filter(text => text).join(" ")
        if (app.id === browser) return here.browserLock() === "home" ? qsTr("It is the browser you use yourself, with your sign-ins. Its parental lock is on: other sites than those on its first page need the PIN you set there.")
            : qsTr("It is the browser you use yourself, with your sign-ins. Every website opens, and YouTube also without an account. The parental lock in its own settings can keep it to the sites on its first page.")
        if (app.browser) return [app.about, qsTr("Every website opens in it.")].filter(text => text).join(". ").replace("..", ".")
        if (app.web === "other") return qsTr("A website. Its browser leads to other websites too.")
        if (app.web) return here.browserLock() === "home" ? qsTr("A website that opens in Crumpet Browser. Its parental lock is on: other sites than those on its first page need the PIN you set there.")
            : qsTr("A website that opens in Crumpet Browser, which leads to other websites too.")
        if (app.id === "io.github.oncrumpet.photos") return qsTr("It shows every photo and video on this device and on USB sticks.")
        if (app.id === "io.github.oncrumpet.live") return qsTr("Every free channel of the aerial, at any hour. Nothing is held back by age.")
        if (app.id === "io.github.oncrumpet.radio") return qsTr("Radio stations from the whole world, and the music in this TV's folders. Nothing is held back by age.")
        return app.about || ""
    }
}
