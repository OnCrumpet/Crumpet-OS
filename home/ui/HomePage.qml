import QtQuick

FocusScope {
    id: page
    signal wanted(string what)
    signal options(var app, bool isWindow, string group)
    signal explain(var news)
    property string moving: ""
    property int messages: 0           // that nobody has read yet

    readonly property var groups: [
        { name: "home", title: "", list: [...liked, ...apps.home.filter(app => !liked.some(one => one.id === app.id))] },
        { name: "start", title: qsTr("Get started"), list: starters },
        { name: "others", title: qsTr("More apps"), list: apps.others },
        { name: "tools", title: qsTr("System tools"), list: device.showTools ? apps.tools : [] },
        // Below the others, which stay where they are when it comes and goes. Somebody counts the presses.
        { name: "open", title: qsTr("Open now"), list: windows.open }
    ]
    // For a new device, which has nothing to watch or play yet. One goes when it is there. Another
    // app: its name in Crumpet Market, which is the one on Flathub.
    readonly property string browser: "io.github.oncrumpet.browser"
    readonly property string radio: "io.github.oncrumpet.radio"
    OnTv { id: onTv; country: place.country; language: place.language }
    readonly property var ideas: [
        // Its own page for TVs works with a remote. Most sites are made for a mouse.
        { id: "youtube", web: "https://www.youtube.com/tv", there: onTv.tube, name: "YouTube", about: stoppedVideo ? qsTr("Goes on where you stopped. For its first page, hold OK.") : qsTr("No account? Choose “More options”, then “Watch as guest”."), sign: "film", colour: "#7a3b52" },
        ...onTv.inChinese.map(one => one.live ? Object.assign({}, one, { about: qsTr("%1. Press OK there before any arrow: that fills the screen.").arg(one.about) }) : one),
        { id: "freetv", web: "https://pluto.tv/live-tv", there: onTv.films, name: qsTr("TV: films and series"), about: qsTr("Free channels on Pluto TV, with adverts. No account needed."), sign: "screen", colour: "#2f4f7a" },
        { id: "daytime", web: onTv.daytime, there: !!onTv.daytime, name: qsTr("Game shows, soaps"), about: qsTr("Free channels on Pluto TV, with adverts. No account needed."), sign: "people", colour: "#584a86" },
        { id: "tvnews", web: onTv.news ? "https://www.youtube.com/tv#/channel?c=" + onTv.news[1] : "", there: !!onTv.news, name: qsTr("News on TV"),
            about: onTv.news ? qsTr("%1 on YouTube. If it doesn't start by itself, press OK there.").arg(onTv.news[0]) : "", sign: "news", colour: "#6b2f3a" },
        { id: "sites", web: "", name: qsTr("Other websites"), about: qsTr("Type an address or search, in Crumpet Browser."), sign: "globe", colour: "#2f5f73" },
        { id: radio, ours: true, sign: "music", colour: "#4a5a34" },
        // The radio app opens at the news stations of the country. It plays nothing by itself.
        { id: "news", station: "news", name: qsTr("News on the radio"), about: qsTr("News and talk stations from your country."), sign: "news", colour: "#7a4a2f" },
        { id: "net.supertuxkart.SuperTuxKart", offered: true, name: "SuperTuxKart", about: qsTr("A free racing game for one or more people."), sign: "flag", colour: "#3f7048" },
        { id: "com.valvesoftware.Steam", machine: "x86_64", offered: true, name: "Steam", about: qsTr("The PC games you have there. Best with a controller."), sign: "controller", colour: "#34466b" },
        { id: "bluetooth", setting: true, name: qsTr("Headphones and controllers"), about: qsTr("Connect them over Bluetooth."), sign: "headphones", colour: "#584a86" },
        { id: "children", setting: true, name: qsTr("Children on this TV?"), about: qsTr("Their own home screen, apps and time limit."), sign: "people", colour: "#2f6b5e" },
        { id: "io.github.oncrumpet.market", find: true, name: qsTr("More to find"), about: qsTr("Crumpet Market shows what runs on this device."), sign: "market", colour: "#8a4a2c" }
    ]
    /// The one that stands for the same thing as this app, if any.
    function ideaOf(app) { return ideas.find(one => one.id === app.id || (one.web && app.web && one.name === app.name)) || null }
    /// Before an app is removed: what stands for the same thing is not offered again at once. A website was there beside it all
    /// the time, and who had two now wants the other.
    function removing(app) { const idea = ideaOf(app); if (idea && !idea.web) { device.refuse(idea.id); device.like(idea.id, false) } }
    /// What there is of them here, whether or not somebody took it off the row.
    readonly property var fitting: {
        const here = id => apps.home.find(a => a.id === id) || apps.others.find(a => a.id === id)
        const has = id => !!here(id)
        return ideas.filter(one => one.id === "children" ? family.works && family.canPin && !family.children.length
            : one.setting ? bluetooth.able && !bluetooth.devices.some(d => d.paired)
            : one.station ? has(radio) : one.ours ? has(one.id) : one.web !== undefined ? has(browser) && one.there !== false : one.find ? has(one.id) : has("io.github.oncrumpet.market") && !has(one.id) && (!one.machine || one.machine === device.machine))
            // One of ours that is there already has a name and a sentence of its own, in every language.
            .map(one => { const app = one.ours ? here(one.id) : null; return app ? Object.assign({}, one, { name: app.name, about: app.about || "" }) : one })
            // Its own picture says more than a drawing, where this device has one.
            .map(one => { const icon = one.id.includes(".") ? apps.pictureOf(one.id) : ""; return icon ? Object.assign({}, one, { icon: icon, sign: "" }) : one })
    }
    /// What somebody likes to watch or hear, chosen in the first setup or here. It stands before the apps.
    /// One of our own apps is that app itself, with all that can be done with it, and does not stand there twice.
    readonly property var liked: device.liked.map(id => fitting.find(one => one.id === id)).filter(one => one)
        .map(one => one.ours ? apps.home.find(app => app.id === one.id) || apps.others.find(app => app.id === one.id) : Object.assign({ idea: true }, one))
        .filter(one => one) // `fitting` may still name an app for a moment that has just gone.
    readonly property var starters: device.suggests ? fitting.filter(one => !device.refused.includes(one.id) && !device.liked.includes(one.id)) : []
    /// With a number that is new each time before the "#": where only what follows it changes, an open page doesn't load again,
    /// and YouTube stays where it was.
    function anew(address) { return encodeURI(address).replace("#", "?a=" + Date.now() + "#") }
    function hostOf(address) { return (/^https:\/\/(?:www\.)?([^\/?#]+)/.exec(address || "") || ["", ""])[1] }
    /// The address that was opened last from here, without that number.
    function lastSite() { return apps.site().replace(/\?a=\d+#/, "#") }
    /// Whether the last video in the browser was on this site. Loading it anew would lose the spot. The browser names the site of the video
    /// (`playing.now.title`), but not the page that is open now, so holding OK offers the site itself, and so does a second press soon after.
    /// A tile for a broadcaster always leads to what is on now, and one for a search only to a video that was chosen there.
    function stopped(one) {
        const site = hostOf(one.web), last = lastSite()
        if (one.live) return false
        // Pluto TV's films and its soaps are two tiles for one site.
        const shares = !!one.web && ideas.some(other => other.id !== one.id && other.web && !other.web.includes("#") && hostOf(other.web) === site)
        return !!windows.windowOf(browser) && playing.now.id === browser && !!site && playing.now.title === site
            && playedAt === apps.site() && (one.web.includes("#/search") || shares ? last === one.web : !one.web.includes("#") && !last.includes("#/channel"))
    }
    /// The address that was open when a video last began there. After another one was opened nothing has played yet, and a site such as YouTube
    /// forgets a list of results while it is out of sight.
    property var playedAt: null
    readonly property bool browserPlays: playing.plays && playing.now.id === browser
    onBrowserPlaysChanged: if (browserPlays) playedAt = apps.site()
    /// The video on YouTube that was stopped before the browser was closed or the TV restarted, or nothing.
    property string stoppedVideo: ""
    function lookBack() { stoppedVideo = windows.windowOf(browser) ? "" : apps.leftVideo() }
    readonly property bool browserOpen: windows.open.some(one => one.id === browser)
    onBrowserOpenChanged: lookBack()
    /// Whether this tile leads to a video that was stopped, and not to the site's first page.
    function goesOn(one) { return stopped(one) || one.id === "youtube" && !windows.windowOf(browser) && !!apps.leftVideo() }
    /// What stands under the name of a tile. Home stops a video, and who pressed it wants to know that it is not lost.
    function said(app) {
        // What plays is asked first: the line follows that, and hears nothing of a window that opens.
        const its = app.web ? playing.now.id === browser && stopped(app) : app.id === playing.now.id && windows.windowOf(app.id) !== ""
        if (its && !playing.plays) return app.web ? qsTr("Goes on where you stopped. For its first page, hold OK.") : qsTr("It has stopped. OK leads back to it.")
        return app.about || ""
    }
    /// What the window of the browser is called: the site with the last video there. Who pressed "YouTube" never opened a "Crumpet Browser".
    readonly property string videoSite: playing.now.id === browser ? playing.now.title || "" : ""
    onVideoSiteChanged: {
        if (!videoSite) return // The radio plays, or nothing does. The browser is where it was.
        const isSite = /^[^\s\/]+\.[^\s\/.]*[a-z][^\s\/.]*$/.test(videoSite) // not a number, nor the title of a film
        windows.callBrowser(videoSite, !isSite ? "" : ({ "youtube.com": "YouTube", "pluto.tv": "Pluto TV" })[videoSite] || videoSite)
    }
    signal cameBack(string name)
    property real cameBackAt: 0
    /// `afresh`: from its first page, whatever was stopped there.
    function begin(one, afresh) {
        if (one.setting) { wanted(one.id); return }
        if (one.ours) {
            const its = windows.windowOf(one.id)
            if (its) windows.goTo(its); else apps.start(one.id)
            return
        }
        if (one.station) {
            const its = windows.windowOf(radio)
            apps.startWith(radio, "radio://" + one.station)
            if (its) windows.goTo(its)
            return
        }
        const web = one.web !== undefined
        if (web && !afresh && Date.now() - cameBackAt < 1500) return // OK pressed twice, before the browser is in front
        if (web && !afresh && stopped(one) && Date.now() - cameBackAt > 20000) { cameBackAt = Date.now(); windows.goTo(windows.windowOf(browser)); cameBack(one.name); return }
        const before = one.id === "youtube" && !afresh && !windows.windowOf(browser) ? apps.leftVideo() : ""
        if (web) playedAt = null
        if (before) { apps.startWith(browser, anew(before), { name: one.name, sign: one.sign, colour: one.colour }); return }
        const open = windows.windowOf("io.github.oncrumpet.market")
        // Also when it is open: without an address it shows its first page again. It comes to the front by
        // itself then. Before, it still shows the page that was open there.
        if (web) { one.web ? apps.startWith(browser, anew(one.web), { name: one.name, sign: one.sign, colour: one.colour }) : apps.start(browser); return }
        if (!one.find) apps.showInMarket(one.id)
        else if (!open) apps.start(one.id)
        if (open) windows.goTo(open)
    }
    readonly property var shown: groups.filter(group => group.list.length > 0)
    readonly property bool hasNews: !!device.news.title // Not whether it is seen: nothing is, behind the settings.
    property string at: "home"                     // the row, "bar" or "news"
    property string lastRow: "home"
    readonly property int row: Math.max(0, shown.findIndex(group => group.name === lastRow))
    readonly property var item: rows.count ? rowOf(shown[row] ? shown[row].name : "home") : null
    readonly property var app: item ? item.chosen : null
    // What goes on playing there, such as the radio, is said instead of what the app is for.
    // Not at once: an app that Home stops, such as Live TV, needs a moment for that.
    property bool settled: true
    Timer { interval: 2500; running: windows.atHome && !page.settled; onTriggered: page.settled = true }
    Connections { target: windows; function onAtHomeChanged() { if (!windows.atHome) page.settled = false } }
    readonly property string heard: playing.plays && settled && app && app.id === playing.now.id ? playing.now.title || "" : ""
    readonly property color light: app && app.colour ? app.colour : Look.surface
    // The app one came from, for the way back.
    readonly property var last: windows.open.length ? windows.open[0] : null

    // With large words the screen holds less. The row with its names has to fit, and so has a bit of
    // the next one, or nobody would know that there is more. What is over it makes room.
    readonly property real rowsAt: Math.min(hasNews ? 548 : 496, height / Look.u - (item ? item.height / Look.u : 330) - 8, Math.max(335, height / Look.u - 400))
    /// Where the small second picture is while one sees this page, as parts of it. In a corner it would lie over tiles.
    /// No wider than the space beside a question (Sheet.qml). Empty: there is no room, as with news.
    readonly property rect cornerPlace: {
        const high = Math.min(0.26 * height, glance.room * Look.u), wide = high * width / height
        if (hasNews || !(high >= 0.18 * height)) return Qt.rect(0, 0, 0, 0)
        return Qt.rect((place.rightToLeft ? glance.x : glance.x + glance.width - wide) / width, glance.y / height, wide / width, high / height)
    }
    readonly property bool hasSmall: !!corner.now.window && cornerPlace.width > 0
    readonly property real heroAt: Math.max(130, Math.min(212, rowsAt - 336))

    function rowOf(name) {
        for (let i = 0; i < rows.count; i++)
            if (rows.itemAt(i) && rows.itemAt(i).name === name) return rows.itemAt(i)
        return null
    }
    function go(name) {
        at = name
        if (name === "bar") { bar.forceActiveFocus(); return }
        if (name === "news") { news.forceActiveFocus(); return }
        lastRow = name
        const next = rowOf(name)
        if (next) next.forceActiveFocus()
    }
    function toStart() {
        moving = ""
        const first = rowOf("home")
        if (first && first.list.length) first.goTo(first.list[0].id)
        const open = rowOf("open")
        if (open) open.rewind()
        go(shown.length ? shown[0].name : "bar")
    }
    property var wasAt: null          // where it was when an app came to the front
    /// An app is in front now. The mark goes to it already, or it would jump once the page is seen again.
    function leftFor(one) {
        moving = ""
        const first = rowOf("home"), open = rowOf("open")
        const pressed = rowOf(at), opens = a => one.id === (a.web !== undefined ? browser : a.station ? radio : a.ours || a.find ? a.id : a.offered ? "io.github.oncrumpet.market" : "")
        if (!wasAt) wasAt = { at: at, row: lastRow, id: first && first.chosen ? first.chosen.id : "", pressed: pressed && pressed.chosen ? pressed.chosen.id : "" }
        // It was started here, also as a website in the browser.
        if (wasAt.at === "home" && windows.windowOf(wasAt.id) === one.window) { first.goTo(wasAt.id); mark("home") }
        else if (wasAt.at === "home" && liked.some(a => a.idea && a.id === wasAt.id && opens(a))) { first.goTo(wasAt.id); mark("home") }
        else if (wasAt.at === "start" && starters.some(a => a.id === wasAt.pressed && opens(a))) { rowOf("start").goTo(wasAt.pressed); mark("start") }
        // It was asked for in words, or "Open now" led to it: to the tile of that site, and not to the browser's.
        else if (one.id === browser && siteTile()) { first.goTo(siteTile().id); mark("home") }
        // Always the same place for the same app, wherever it was opened.
        else if (apps.home.some(a => a.id === one.id)) { first.goTo(one.id); mark("home") }
        else if (open) { open.goTo(one.window); mark("open") }
    }
    /// The tile on the first row for the site that was opened last from here, if there is one.
    function siteTile() { const site = hostOf(apps.site()); return site ? liked.find(a => a.web === lastSite()) || liked.find(a => a.web && !a.web.includes("#") && hostOf(a.web) === site) : undefined }
    function mark(name) {
        const one = name === "bar" ? bar : name === "news" ? news : rowOf(name)
        if (!one) return
        at = name
        if (one !== bar && one !== news) lastRow = name
        one.focus = true // Not the keys as well: another page or an app may have them.
    }
    /// When the app was closed there is nothing to go back to, and the page is as one left it.
    function arrived(closed) {
        if (closed && wasAt) {
            if (wasAt.id && rowOf("home")) rowOf("home").goTo(wasAt.id)
            lastRow = wasAt.row
            const there = wasAt.at === "bar" || (wasAt.at === "news" && hasNews) || shown.some(group => group.name === wasAt.at)
            mark(there ? wasAt.at : shown.length ? shown[0].name : "bar")
            Qt.callLater(mend)
        }
        wasAt = null
    }
    function step(by) {
        const was = at
        stepBy(by)
        if (at !== was) Look.click("move")
    }
    function stepBy(by) {
        const next = row + by
        if (at === "bar" && by > 0 && hasNews) go("news")
        else if (at === "bar" || at === "news") { if (by < 0) { if (at === "news") bar.toFirst(); go("bar") } else if (shown.length) go(shown[row].name) }
        else if (next < 0) { bar.toFirst(); go(hasNews ? "news" : "bar") }
        else if (next < shown.length) {
            // Straight up or down, to what is there on the screen.
            const from = rowOf(at), to = rowOf(shown[next].name), middle = from ? from.middle() : 0
            go(shown[next].name)
            if (from && to) to.enter(middle)
            if (from && from.window) from.rewind()
        }
    }
    // A row that was on may be gone: the last open app closed. So may the news, once it was read.
    // Only while the keys are here: the settings or the menu may have them. It looks again when they come back.
    function mend() {
        if (!activeFocus) return
        if (at === "news" && !hasNews) toStart()
        else if (at !== "news" && at !== "bar" && shown.length && !shown.some(g => g.name === at)) go(shown[Math.min(row, shown.length - 1)].name)
    }
    onShownChanged: Qt.callLater(mend)
    onHasNewsChanged: Qt.callLater(mend)
    onActiveFocusChanged: Qt.callLater(mend)

    Keys.onPressed: event => {
        if (apps.starting.id) {
            if (press.isBack(event.key)) { apps.callOff(); if (!windows.atHome) windows.goHome() }
            event.accepted = true
        } else if (moving) {
            if (event.key === Qt.Key_Left) apps.move(moving, place.rightToLeft ? 1 : -1)
            else if (event.key === Qt.Key_Right) apps.move(moving, place.rightToLeft ? -1 : 1)
            else if (press.isBack(event.key)) moving = ""
            event.accepted = true
        } else if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) {
            // The row would have taken it if there were more that way.
            const line = at === "bar" || at === "news" ? null : rowOf(at)
            if (line && !event.isAutoRepeat) line.bump(event.key === Qt.Key_Right)
            event.accepted = true
        } else if (event.key === Qt.Key_Down) { step(1); event.accepted = true }
        else if (event.key === Qt.Key_Up) { step(-1); event.accepted = true }
        else if (press.isBack(event.key) && !event.isAutoRepeat) {
            Look.click("back")
            // An app came up while the key was on its way here. Back leads out of that, not into the one before.
            if (!windows.atHome) windows.goHome()
            else if (at === "home" && page.last) windows.goTo(page.last.window)
            else toStart()
            event.accepted = true
        }
    }
    Press { id: press }

    // What the remote is on, in large.
    Column {
        id: hero
        // With large words there is room for one line of them, so it is a long one.
        readonly property bool brief: page.rowsAt - page.heroAt < 260
        anchors { left: parent.left; leftMargin: Look.side }
        y: page.heroAt * Look.u
        width: glance.visible || page.hasSmall ? parent.width - 2 * Look.side - glance.width - 60 * Look.u : brief ? parent.width - 2 * Look.side : parent.width * 0.7
        // Closer with large words, or the keys under them touch the frame of the chosen tile.
        spacing: (brief ? 9 : 14) * Look.u
        opacity: page.at === "bar" || page.at === "news" ? 0.35 : 1
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
        Words {
            width: parent.width
            text: page.app ? page.app.name : ""
            // With large words there is no room for both, and the name is under its tile too.
            opacity: hasNews && page.heroAt < 206 ? 0 : 1
            font { pixelSize: (hints.few ? 56 : 76) * Look.u; weight: Font.Bold; letterSpacing: -1.5 * Look.u }
            // Arabic letters take taller lines, and the last one would lie over the title of the row.
            lineHeightMode: hero.brief ? Text.FixedHeight : Text.ProportionalHeight
            lineHeight: hero.brief ? font.pixelSize * 1.25 : 1
        }
        Words {
            width: parent.width
            // The pictures of "Open now" are higher. With the largest words this would push the keys under
            // it into the title of that row.
            visible: text !== "" && page.rowsAt - page.heroAt >= 190
            text: !page.app ? "" : page.heard ? qsTr("Playing: %1").arg(page.heard) : page.lastRow === "open" && page.app.title && page.app.title !== page.app.name ? page.app.title : page.said(page.app)
            color: Look.dim
            font.pixelSize: 32 * Look.u
            wrapMode: Text.Wrap
            maximumLineCount: hero.brief ? 1 : 2
            lineHeightMode: hero.brief ? Text.FixedHeight : Text.ProportionalHeight
            lineHeight: hero.brief ? font.pixelSize * 1.25 : 1
        }
        // What the keys do here. Said small, and only what is not obvious.
        Row {
            // The other two are only there when all fit.
            readonly property bool roomy: wide <= room
            readonly property real wide: [okHint, holdHint, backHint, homeHint].reduce((sum, one) => sum + (one.wanted ? one.width + spacing : 0), 0)
            readonly property real room: glance.visible || page.hasSmall ? hero.width : page.width - 2 * Look.side
            anchors.left: parent.left
            readonly property bool few: page.rowsAt - page.heroAt < 300 // only what matters most
            id: hints
            topPadding: few ? 0 : 12 * Look.u
            spacing: 36 * Look.u
            component Hint: Row {
                property string key
                property string does
                property bool wanted: true
                property real room: 10000
                spacing: 12 * Look.u
                Rectangle {
                    id: pill
                    width: name.width + 28 * Look.u; height: 44 * Look.u; radius: height / 2; color: "#24ffffff"
                    anchors.verticalCenter: parent.verticalCenter
                    Words { id: name; anchors.centerIn: parent; text: parent.parent.key; font { pixelSize: 25 * Look.u; weight: Font.DemiBold } }
                }
                Words { text: parent.does; width: Math.min(implicitWidth, parent.room - pill.width - parent.spacing); color: Look.dim; font.pixelSize: 27 * Look.u; anchors.verticalCenter: parent.verticalCenter }
            }
            Hint { visible: page.moving !== ""; key: "◀ ▶"; does: qsTr("move it") }
            Hint { visible: page.moving !== ""; key: pads.buttons.ok || qsTr("OK"); does: qsTr("leave it here") }
            Hint { id: okHint; visible: wanted && hints.roomy; wanted: !hints.few && !page.moving && (page.at === "start" || page.at === "home") && page.app !== null && page.app.offered === true; key: pads.buttons.ok || qsTr("OK"); does: qsTr("see it in Crumpet Market") }
            Hint { id: holdHint; visible: wanted; wanted: !page.moving; key: pads.buttons.more || qsTr("Hold OK"); does: qsTr("more choices") }
            Hint { id: backHint; room: 620 * Look.u; visible: wanted && hints.roomy; wanted: !page.moving && page.last !== null && page.at === "home"; key: pads.buttons.back || qsTr("Back"); does: page.last ? qsTr("return to %1").arg(page.last.name) : "" }
            Hint { id: homeHint; room: hints.roomy ? 10000 : hints.room - holdHint.width - hints.spacing; visible: wanted; wanted: !page.moving; key: pads.buttons.ok && !pads.buttons.home ? qsTr("Hold the middle button") : qsTr("Hold Home"); does: qsTr("quick menu, in any app") }
        }
    }

    // An app that is open shows where one was in it, before one goes back. Not while "Open now", in
    // the row below, shows the same picture: the audience found it twice on one screen.
    Rectangle {
        id: glance
        readonly property var open: page.app && page.at !== "bar" && page.lastRow !== "open" && page.lastRow !== "start" ? windows.open.find(w => w.id === page.app.id) : null
        readonly property real room: page.rowsAt - 150 - 36
        readonly property bool twice: page.row + 1 < page.shown.length && page.shown[page.row + 1].name === "open"
        visible: !!open && !twice && before.status === Image.Ready && room >= 200 && !hasNews && !page.hasSmall
        anchors { right: parent.right; rightMargin: Look.side }
        y: 150 * Look.u
        height: Math.min(340, room) * Look.u
        width: height * 16 / 9
        color: "transparent" // without round corners: the picture has none, as in "Open now"
        Image {
            id: before
            anchors.fill: parent
            source: glance.open ? glance.open.picture || "" : ""
        }
        Rectangle { anchors.fill: parent; color: "transparent"; border { width: 2 * Look.u; color: Look.line } }
    }

    Item {
        id: field
        // The row the remote is on is always at the same height; those above it are gone.
        property real gone: page.item ? page.item.y : 0
        Behavior on gone { NumberAnimation { duration: Look.smooth; easing.type: Easing.OutCubic } }
        y: page.rowsAt * Look.u - gone
        width: parent.width
        Column {
            width: parent.width
            Repeater {
                id: rows
                model: page.groups.length
                AppRow {
                    id: line
                    required property int index
                    readonly property var group: page.groups[index]
                    readonly property string name: group.name
                    title: group.title
                    list: group.list
                    window: name === "open"
                    says: page.said
                    moving: name === "home" ? page.moving : ""
                    visible: list.length > 0
                    opacity: page.item && y < page.item.y ? 0 : page.at === name || Look.contrast ? 1 : 0.62
                    Behavior on opacity { NumberAnimation { duration: Look.smooth } }
                    onActiveFocusChanged: if (activeFocus) { page.at = name; page.lastRow = name }
                    onOpened: app => {
                        if (page.moving) { page.moving = ""; return }
                        if (name === "start" || app.idea) { page.begin(app); return }
                        const open = app.window || windows.windowOf(app.id)
                        // Its only window is the small picture, with a video from some website. Who wants the browser beside
                        // that gets it, and is asked first if it can't keep both.
                        if (open && app.id === page.browser && !app.window && open === corner.now.window) apps.start(app.id)
                        else if (open) windows.goTo(open)
                        else apps.start(app.id)
                    }
                    onMore: app => page.options(app, name === "open", name)
                }
            }
        }
    }

    TopBar {
        id: bar
        y: 48 * Look.u
        width: parent.width
        messages: page.messages
        onWanted: what => page.wanted(what)
        onActiveFocusChanged: if (activeFocus) page.at = "bar"
    }
    // What the system did by itself, such as going back a version. Only there until it was read.
    Rectangle {
        id: news
        readonly property bool chosen: activeFocus
        visible: page.hasNews
        x: Look.side
        y: 138 * Look.u
        width: Math.min(what.width + 56 * Look.u, parent.width - 2 * Look.side)
        height: 60 * Look.u
        radius: height / 2
        color: chosen ? Look.text : "#14ffffff"
        border { width: chosen ? 0 : 1; color: Look.line }
        Accessible.role: Accessible.Button
        Accessible.name: device.news.title || ""
        readonly property var spoken: [device.news.title]
        onActiveFocusChanged: if (activeFocus) page.at = "news"
        Press { id: read; onPressed: page.explain(device.news) }
        Keys.onPressed: event => read.keyDown(event)
        TapHandler { onTapped: page.explain(device.news) }
        Row {
            id: what
            anchors { left: parent.left; leftMargin: 28 * Look.u; verticalCenter: parent.verticalCenter }
            spacing: 16 * Look.u
            Sign { name: device.news.kind === "held_back" ? "warning" : "info"; size: 30 * Look.u; colour: news.chosen ? Look.onLight : Look.accent; anchors.verticalCenter: parent.verticalCenter }
            Words { text: device.news.title || ""; width: Math.min(implicitWidth, page.width - 2 * Look.side - 102 * Look.u); color: news.chosen ? Look.onLight : Look.text; font { pixelSize: 25 * Look.u; weight: Font.DemiBold } anchors.verticalCenter: parent.verticalCenter }
        }
    }
    Component.onCompleted: { lookBack(); toStart() }
}
