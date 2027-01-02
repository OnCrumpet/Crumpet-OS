import QtQuick

FocusScope {
    id: page
    signal back
    signal ask(var what)
    signal type(var what)
    signal takeBack(string topic)     // what was asked about this has settled itself
    signal tell(string title, string text)
    signal wantsPin(var then)          // a new one is chosen, then `then` is run, if there is one
    signal changesPin()
    signal endsPin()
    signal wantsHelp()
    signal wantsApp(string id)
    property Inbox inbox: null
    property bool seen: true           // nothing is in front of the page, and the screen is on
    onSeenChanged: readMessages()
    signal givesAway                   // the remote, to whoever says so next
    property bool typing: false
    readonly property string spokenTitle: qsTr("Settings")
    property string section: "network"
    /// The page that says how far an update is, is on the screen.
    readonly property bool watching: visible && section === "system"
    // The list one has gone into from a section, or an empty text: "languages", "countries",
    // "allCountries", "keyboards", "allKeyboards", "zones", "modes", "?" for the regions of the
    // world, or such a region.
    property string inside: ""
    property var trail: []             // where the remote was on the way there

    readonly property var sections: [
        { name: "network", label: qsTr("Network"), sign: "wifi-3" },
        { name: "bluetooth", label: qsTr("Bluetooth"), sign: "headphones" },
        { name: "sound", label: qsTr("Sound"), sign: "sound" },
        { name: "picture", label: qsTr("Picture"), sign: "screen" },
        { name: "tv", label: qsTr("TV and its remote"), sign: "remote" },
        ...(family.works && (family.canPin || family.children.length) ? [{ name: "children", label: qsTr("Children"), sign: "people" }] : []),
        { name: "place", label: qsTr("Language and country"), sign: "globe" },
        { name: "time", label: qsTr("Date and time"), sign: "clock" },
        { name: "home", label: qsTr("Home screen"), sign: "home" },
        { name: "messages", label: qsTr("Messages"), sign: "bell" },
        { name: "privacy", label: qsTr("Privacy"), sign: "eye" },
        { name: "system", label: qsTr("Updates and system"), sign: "update" },
        { name: "help", label: qsTr("Help"), sign: "question" }
    ]
    readonly property var lines: inside ? linesInside() : section === "place" ? placeLines() : section === "network" ? networkLines() : section === "bluetooth" ? bluetoothLines() : section === "tv" ? tvLines() : section === "sound" ? soundLines() : section === "picture" ? pictureLines()
        : section === "time" ? timeLines() : section === "home" ? homeLines() : section === "messages" ? messageLines() : section === "privacy" ? privacyLines() : section === "children" ? childrenPages.lines() : section === "help" ? helpLines() : systemLines()

    ChildrenSettings { id: childrenPages; page: page; onMoved: right.toFirst(); onWantsPin: then => page.wantsPin(then) }

    function show(name) {
        childrenPages.reset()
        section = name || "network"
        inside = ""
        trail = []
        left.currentIndex = left.stay = sections.findIndex(s => s.name === section)
        opened()
        if (name) { right.toFirst(); right.forceActiveFocus(); right.look() } else left.forceActiveFocus()
    }
    function go(to) {
        trail = [...trail, right.currentIndex]
        inside = to
        right.toUsed()
    }
    /// One list back, or with `all` out of them all.
    function up(all) {
        const at = all ? trail[0] : trail[trail.length - 1]
        const before = { allCountries: "countries", allKeyboards: "keyboards", "?": "zones" }
        inside = all ? "" : before[inside] || (device.regions().includes(inside) ? "?" : "")
        trail = inside ? trail.slice(0, -1) : []
        if (at > 0 && right.stops(right.list[at])) right.currentIndex = right.stay = at
        else right.toFirst()
    }
    function opened() {
        if (section === "network") network.look()
        if (section === "picture") device.readPicture()
        if (section === "system") { device.readSystem(); if (systemPin.can) systemPin.look(); oldSystem.look() }
        if (section === "tv") tv.ask()
        readMessages()
    }

    function strengthSign(strength) { return strength > 66 ? "wifi-3" : strength > 33 ? "wifi-2" : "wifi-1" }
    function join(name, wrong) {
        type({ title: wrong ? qsTr("That did not work. The password of %1 again").arg(name) : qsTr("The password of %1").arg(name),
               secret: true, least: 8, done: password => network.join(name, password) })
    }
    function networkLines() {
        const lines = [{ kind: "says", sign: network.kind === "cable" ? "cable" : network.kind === "wifi" ? strengthSign(network.strength) : "offline",
            label: network.kind === "none" ? qsTr("Not connected") : network.kind === "cable" ? qsTr("Connected by cable") : qsTr("Connected to %1").arg(network.name),
            about: network.address ? qsTr("Address %1").arg(network.address) : "" }]
        const phones = !casting.able ? [] : [{ kind: "switch", label: qsTr("Phones and computers always find this TV"), sign: "nearby", value: casting.on,
            about: qsTr("For casting. If this is off, they find it only while “Cast to this TV” is open. You are asked here before a new one may show anything."),
            run: () => { if (!casting.choose(!casting.on)) page.tell(qsTr("That did not work"), qsTr("This could not be kept. The storage may be full.")) } }]
        if (!network.hasWifi) {
            lines.push({ kind: "says", sign: "wifi-3", label: qsTr("This device has no Wi-Fi"),
                about: network.kind === "cable" ? qsTr("The cable is all it needs. A USB adapter can add Wi-Fi.") : qsTr("Plug in a network cable, or add Wi-Fi with a USB adapter.") })
            return [...lines, ...phones]
        }
        lines.push({ kind: "switch", label: qsTr("Wi-Fi"), value: network.wifiOn, run: () => network.wifiOn = !network.wifiOn }, ...phones)
        if (network.wifiOn) {
            lines.push({ kind: "head", label: network.networks.length ? qsTr("Networks") : qsTr("Looking for networks") })
            for (const n of network.networks)
                lines.push({ kind: "choice", label: n.name, value: n.used, sign: strengthSign(n.strength),
                    says: network.joining === n.name ? qsTr("Connecting") : n.used ? qsTr("Connected") : n.known ? qsTr("Saved") : n.locked || n.cannot ? "" : qsTr("Open to anyone"),
                    run: () => {
                        if (n.known) ask({ title: n.name, choices: [
                            ...(n.used ? [] : [{ label: qsTr("Connect"), sign: "wifi-3", run: () => network.join(n.name, "") }]),
                            { label: qsTr("Forget it"), sign: "delete", about: qsTr("Its password is needed again after that."), run: () => network.forget(n.name) }] })
                        else if (n.cannot) ask({ title: qsTr("%1 cannot be joined here yet").arg(n.name), text: qsTr("It is of a kind that needs more than a password, or that is too old to be safe."), choices: [{ label: qsTr("All right") }] })
                        else if (n.locked) join(n.name, false)
                        else network.join(n.name, "")
                    } })
        }
        return lines
    }
    // It may be what the person holds, and the only way to undo this.
    function sure(d, title, label, does) {
        ask({ title: title, text: qsTr("%1 stops working here. If you use nothing else, you cannot come back to this page.").arg(d.name),
              choices: [{ label: qsTr("Leave it as it is") }, { label: label, danger: true, run: does }] })
    }
    function bluetoothLines() {
        if (!bluetooth.able) return [{ kind: "says", sign: "headphones", label: qsTr("This device has no Bluetooth"), about: qsTr("A small USB adapter can add it, for headphones, controllers and remotes.") }]
        const lines = [{ kind: "switch", label: qsTr("Bluetooth"), value: bluetooth.on, run: () => {
            const held = bluetooth.devices.find(d => d.connected && d.steers)
            if (bluetooth.on && held) sure(held, qsTr("Turn Bluetooth off?"), qsTr("Turn it off"), () => bluetooth.turn(false))
            else bluetooth.turn(!bluetooth.on)
        } }]
        if (!bluetooth.on) return lines
        const line = d => ({ kind: "choice", label: d.name, sign: d.sign, value: d.paired && d.connected,
            says: bluetooth.busy === d.id ? qsTr("Connecting") : [d.battery >= 0 ? qsTr("Battery %1%").arg(d.battery) : "", !d.paired ? "" : d.connected ? qsTr("Connected") : qsTr("Not connected")].filter(s => s).join(", "),
            run: () => {
                const steersNow = d.connected && d.steers
                if (bluetooth.busy === d.id) ask({ title: d.name, choices: [{ label: qsTr("Stop connecting"), sign: "close", run: () => bluetooth.giveUp() }] })
                else if (!d.paired) bluetooth.connectTo(d.id)
                else ask({ title: d.name, choices: [
                    d.connected ? { label: qsTr("Disconnect"), sign: "close", run: () => steersNow ? sure(d, qsTr("Disconnect %1?").arg(d.name), qsTr("Disconnect"), () => bluetooth.disconnectFrom(d.id)) : bluetooth.disconnectFrom(d.id) } : { label: qsTr("Connect"), sign: d.sign, run: () => bluetooth.connectTo(d.id) },
                    { label: qsTr("Forget it"), sign: "delete", about: qsTr("It has to be paired again after that."), run: () => steersNow ? sure(d, qsTr("Forget %1?").arg(d.name), qsTr("Forget it"), () => bluetooth.forget(d.id)) : bluetooth.forget(d.id) }] })
            } })
        const part = (label, some) => { if (some.length) lines.push({ kind: "head", label: label }, ...some.map(line)) }
        part(qsTr("Yours"), bluetooth.devices.filter(d => d.paired))
        part(qsTr("Found nearby"), bluetooth.devices.filter(d => !d.paired && d.useful))
        lines.push({ kind: "says", sign: "nearby", label: qsTr("Looking for more"), about: qsTr("Set the remote, controller or headphones to pair. It is often a button that is held until a light blinks.") })
        part(qsTr("Phones, computers and others"), bluetooth.devices.filter(d => !d.paired && !d.useful))
        return lines
    }
    function tvLines() {
        if (!tv.able) return [{ kind: "says", sign: "screen", label: qsTr("This device cannot talk to the TV"), about: qsTr("Most PCs have no part for that (HDMI-CEC). A USB adapter for it adds one. A Bluetooth remote works without.") }]
        return [
            { kind: "says", sign: "screen", label: tv.found ? tv.name ? qsTr("Connected to %1").arg(tv.name) : qsTr("Connected to the TV") : qsTr("The TV does not answer"),
              about: tv.found ? "" : qsTr("It has a setting for this, often called HDMI-CEC. Many makers have a name of their own for it.") },
            { kind: "says", sign: "remote", label: qsTr("The TV's remote works here"), about: qsTr("Hold Back to come to the home screen. The blue button opens the quick menu.") },
            { label: qsTr("Show this device on the TV"), sign: "open", run: () => tv.show() },
            { kind: "head", label: qsTr("Turning on and off") },
            { kind: "switch", label: qsTr("Turn the TV on too"), about: qsTr("When this device starts or wakes up."), value: tv.wakes, run: () => tv.wakes = !tv.wakes },
            { kind: "switch", label: qsTr("Turn the TV off too"), about: qsTr("When this device sleeps or is turned off, unless the TV shows something else."), value: tv.rests, run: () => tv.rests = !tv.rests },
            { kind: "switch", label: qsTr("Sleep when the TV is turned off"), about: qsTr("Many devices can then only be woken with their own button."), value: tv.follows, run: () => tv.follows = !tv.follows }]
    }
    function soundLines() {
        if (!sound.works && !sound.outputs.length) return [{ kind: "says", sign: "silent", label: qsTr("Nothing here can play sound") }]
        const lines = [
            { kind: "slider", label: qsTr("Volume"), sign: "sound", value: sound.volume, change: by => sound.step(by * 5) },
            { kind: "switch", label: qsTr("Sound off"), sign: "silent", value: sound.muted, run: () => sound.mute() },
            ...(night.able ? [{ kind: "switch", label: qsTr("Softer loud sounds"), sign: "moon", about: qsTr("Explosions and adverts get quieter, voices stay clear. Good at night."), value: night.on, run: () => night.on = !night.on }] : []),
            { kind: "head", label: qsTr("Where it plays") }]
        for (const o of sound.outputs) lines.push({ kind: "choice", label: o.name, about: o.own || "", value: o.used, run: () => sound.use(o.id) })
        lines.push({ kind: "head", label: qsTr("Home screen") })
        if (music.able) {
            lines.push({ kind: "switch", label: qsTr("Music"), about: qsTr("Soft, and never while something else plays."), value: music.on, run: () => music.on = !music.on })
            if (music.on) lines.push({ kind: "slider", label: qsTr("Volume of the music"), sign: "sound", value: music.volume, change: by => music.volume += by * 5 })
        }
        lines.push({ kind: "switch", label: qsTr("Sounds of the buttons"), about: qsTr("Only here, and never while something plays."), value: device.clicks, run: () => device.clicks = !device.clicks })
        return lines
    }
    readonly property var videoDid: ({
        fsrcnnx: qsTr("Last video: the best filter (AI)."), anime4k: qsTr("Last video: a lighter filter (AI)."), lanczos: qsTr("Last video: the lightest filter (no AI)."),
        slow: qsTr("The graphics chip was too slow for the last video, so it played as it always did."),
        broken: qsTr("This does not work with the graphics chip in this device. Video plays as it always did."),
        waiting: qsTr("Play a video full screen in Crumpet Browser, then come back here to see how it did.") })
    function pictureLines() {
        const lines = [
            // Not to be changed with the arrows: Left is the way back to the list, and made the letters smaller again.
            { kind: "go", label: qsTr("Size of words and pictures"), sign: "screen", about: qsTr("Here, and in many apps when they are opened again"), says: Math.round(device.size * 100) + "%", run: () => go("sizes") },
            { kind: "switch", label: qsTr("High contrast"), sign: "contrast", about: qsTr("White on black, with a line around what can be chosen."), value: device.contrast, run: () => device.contrast = !device.contrast }]
        if (magnifier.able) lines.push({ kind: "switch", label: qsTr("Magnifier"), sign: "zoom", about: qsTr("Enlarges a part of the screen, in every app. The quick menu then has a line for how much."), value: magnifier.offered,
            run: () => { magnifier.offered = !magnifier.offered; magnifier.level = magnifier.offered ? 1 : 0 } })
        // Also where the voice does not know the language, or nobody could switch it off.
        if (aloud.able || aloud.on) lines.push({ kind: "switch", label: qsTr("Read the screen aloud"), sign: "sound", about: qsTr("Here and in the quick menu. Apps have to do it themselves."), value: aloud.on, run: () => aloud.on = !aloud.on })
        if (sharper.able) {
            lines.push({ kind: "switch", label: qsTr("Sharper video"), sign: "film", about: qsTr("Improves 1080p video in the browser on a 4K screen. The graphics chip works harder, so the device can get warmer."), value: sharper.on, run: () => sharper.on = !sharper.on })
            if (sharper.on) lines.push({ kind: "switch", label: qsTr("Show before and after"), about: qsTr("Left half as it was, right half sharper, with a yellow line between. A video without the line plays as it always did."), value: sharper.compares, run: () => sharper.compares = !sharper.compares })
            if (sharper.on && videoDid[sharper.did]) lines.push({ kind: "says", sign: "info", label: videoDid[sharper.did] })
        }
        const best = device.modes.find(m => m.best), used = device.modes.find(m => m.used)
        if (!device.modes.length) return lines
        lines.push({ kind: "head", label: qsTr("Resolution") })
        if (best) lines.push({ kind: "choice", label: qsTr("Suggested by the TV"), about: best.name, value: best.used, run: () => device.setMode(best.id) })
        if (used && !used.best) lines.push({ kind: "choice", label: used.name, value: true })
        if (device.modes.length > 1) lines.push({ kind: "go", label: qsTr("More resolutions"), run: () => go("modes") })
        // Right here: a TV can do more at another socket, and who looks for it does not go on to the end of the page.
        lines.push({ kind: "says", label: qsTr("Is a resolution or rate missing?"), about: qsTr("This is all that the TV and this device can do together here. A different cable, or another socket of the TV, may offer more.") })
        const cannot = qsTr("The TV and this device cannot do it together here. Another socket of the TV, or a setting in it, may help.")
        lines.push({ kind: "head", label: qsTr("Films and games") })
        lines.push(device.hdr === "no" ? { kind: "says", heard: true, sign: "info", label: qsTr("No HDR"), about: cannot }
            : { kind: "switch", label: "HDR", about: qsTr("Brighter lights and more colours, in apps that can do it."), value: device.hdr === "on", run: () => device.setHdr(device.hdr !== "on") })
        lines.push(device.vrr === "no" ? { kind: "says", heard: true, sign: "info", label: qsTr("No changing refresh rate (VRR)"), about: cannot }
            : { kind: "switch", label: qsTr("Changing refresh rate (VRR)"), about: qsTr("Smoother games. Used only by what fills the screen."), value: device.vrr === "on", run: () => device.setVrr(device.vrr !== "on") })
        return lines
    }
    readonly property string countryName: {
        const named = list => (list.find(c => c.id === place.country) || {}).name
        return !place.language || !place.country ? "" : named(place.countries(false)) || named(place.countries(true)) || place.country
    }
    readonly property string keyboardName: {
        const named = list => (list.find(k => k.id === place.keyboard) || {}).name
        return !place.language || !place.keyboard ? "" : named(place.keyboards(false)) || named(place.keyboards(true)) || place.keyboard
    }
    function placeLines() {
        return [
            { kind: "go", label: qsTr("Language"), sign: "globe", says: (place.languages.find(l => l.id === place.language) || { name: "" }).name, run: () => go("languages") },
            { kind: "go", label: qsTr("Country"), sign: "home", about: qsTr("This decides how dates, times and prices look."), says: countryName, run: () => go("countries") },
            { kind: "go", label: qsTr("Keyboard"), sign: "keyboard", about: qsTr("What is printed on the keys of a real one."), says: keyboardName, run: () => go("keyboards") },
            { kind: "says", sign: "info", label: qsTr("Apps that are open follow when they are opened again.") }]
    }
    function linesInside() {
        const choice = (item, used, run) => ({ kind: "choice", label: item.name, about: (item.others || []).join(", "), says: item.time || "", value: item.id === used, run: run })
        const more = (label, to) => ({ kind: "go", label: label, run: () => go(to) })
        if (inside === "sizes") {
            const names = { 10: qsTr("Normal"), 12: qsTr("Large"), 14: qsTr("Larger"), 16: qsTr("Largest") }
            return [8, 9, 10, 11, 12, 13, 14, 15, 16].map(tenths => ({ kind: "choice", label: tenths * 10 + "%", says: names[tenths] || "", letters: tenths / 10 / device.size,
                value: Math.round(device.size * 10) === tenths, run: () => device.size = tenths / 10 }))
        }
        if (inside === "modes") return device.modes.map(m => ({ kind: "choice", label: m.name, value: m.used, says: m.best ? qsTr("Suggested by the TV") : "", run: () => device.setMode(m.id) }))
        if (inside === "languages") return place.languages.map(l => choice(l, place.language, () => { place.changeLanguage(l.id); up(true) }))
        if (inside === "countries" || inside === "allCountries") {
            const lines = place.countries(inside === "allCountries").map(c => choice(c, place.country, () => {
                place.setCountry(c.id)
                const zones = place.zones()
                up(true)
                // One zone was set already. Of several, only the person knows theirs.
                if (zones.length > 1 && !zones.some(z => z.id === device.zone)) go("zones")
            }))
            return inside === "countries" ? [...lines, more(qsTr("Another country"), "allCountries")] : lines
        }
        if (inside === "keyboards" || inside === "allKeyboards") {
            const lines = place.keyboards(inside === "allKeyboards").map(k => choice(k, place.keyboard, () => { place.setKeyboard(k.id); up(true) }))
            return inside === "keyboards" ? [...lines, more(qsTr("Another keyboard"), "allKeyboards")] : lines
        }
        const zone = z => choice(z, device.zone, () => { place.setZone(z.id); up(true) })
        if (inside === "zones") return [...(place.country ? place.zones().map(zone) : []), more(qsTr("Somewhere else"), "?")]
        if (inside === "?") {
            const names = { America: qsTr("America"), Europe: qsTr("Europe"), Asia: qsTr("Asia"), Africa: qsTr("Africa"), Australia: qsTr("Australia"),
                Pacific: qsTr("Pacific"), Atlantic: qsTr("Atlantic"), Indian: qsTr("Indian Ocean"), Antarctica: qsTr("Antarctica") }
            return device.regions().map(r => more(names[r] || r, r))
        }
        return device.zonesIn(inside).map(zone)
    }
    function timeLines() {
        return [
            { kind: "says", label: device.time, about: device.date, sign: "clock" },
            { kind: "go", label: qsTr("Time zone"), says: device.zone.split("/").pop().replace(/_/g, " "), run: () => go("zones") },
            { kind: "switch", label: qsTr("12-hour clock"), value: device.halfDays, run: () => device.halfDays = !device.halfDays }]
    }
    readonly property var colours: ({ orange: qsTr("Orange"), gold: qsTr("Gold"), green: qsTr("Green"), blue: qsTr("Blue"), violet: qsTr("Violet"), pink: qsTr("Pink") })
    readonly property string photos: "io.github.oncrumpet.photos"
    function homeLines() {
        return [
            { label: qsTr("Colour"), about: qsTr("Of what stands out, here and on the home screen."), sign: "dot", tint: Look.deepAccent, says: colours[device.colour] || colours.orange,
              run: () => ask({ title: qsTr("Colour"), choices: Object.keys(colours).map(name => ({ kind: "choice", label: colours[name], sign: "dot", tint: Look.colours[name][1], value: name === device.colour, run: () => device.colour = name })) }) },
            ...(device.behind || apps.has(photos) ? [{ label: qsTr("Picture behind the home screen"), sign: "photos", about: device.contrast ? qsTr("Not shown while high contrast is on.") : qsTr("One of your own photos."),
              run: () => ask({ title: qsTr("Picture behind the home screen"), text: apps.has(photos) ? qsTr("Open a photo in Photos, press OK and choose “Put on home screen”.") : "", choices: [
                  ...(apps.has(photos) ? [{ label: qsTr("Open Photos"), sign: "photos", run: () => apps.start(photos) }] : []),
                  ...(device.behind ? [{ label: qsTr("Take the picture away"), sign: "bin", run: () => device.clearBehind() }] : [])] }) }] : []),
            { kind: "switch", label: qsTr("Less movement"), about: qsTr("Things change at once instead of sliding."), value: device.calm, run: () => device.calm = !device.calm },
            { kind: "switch", label: qsTr("Show “Get started”"), about: qsTr("A row with a few things to add to a new device."), value: device.suggests, run: () => device.suggests = !device.suggests },
            { kind: "switch", label: qsTr("Show system tools"), about: qsTr("A last row with the programs that came with the system, such as a terminal. Most need a mouse."), value: device.showTools, run: () => device.showTools = !device.showTools },
            { kind: "go", label: qsTr("Use Plasma Bigscreen instead"), about: qsTr("KDE's home screen for TVs. You can return from there."), sign: "restart",
              run: () => ask({ title: qsTr("Use Plasma Bigscreen instead?"), text: qsTr("Open apps are closed. To return, open “Crumpet's own home screen” there.") + (family.children.length ? " " + qsTr("The children have no home screens of their own there, and nothing keeps them in one.") : ""), choices: [
                  { label: qsTr("Use Bigscreen"), run: () => device.useBigscreen() }, { label: qsTr("Stay here") }] }) },
            { kind: "head", label: qsTr("Make it yours") },
            { kind: "says", label: qsTr("Every page is a plain file"), about: qsTr("Copy one from /usr/share/crumpet-home/ui to ~/.local/share/crumpet-home/ui and change it. If it does not work, the original is used.") }]
    }
    // One that comes while they are on the screen was read too.
    function readMessages() { if (inbox && visible && seen && section === "messages") inbox.see() }
    Connections { target: page; function onVisibleChanged() { page.readMessages() } }
    Connections { target: page.inbox; function onListChanged() { Qt.callLater(page.readMessages) } }
    readonly property var showing: ({ film: qsTr("Show them, but not during a film"), always: qsTr("Always show them"), never: qsTr("Only keep them") })
    function messageLines() {
        const list = inbox ? inbox.list : []
        /// "14:05", or the day before that.
        const came = one => { const at = new Date(one.when), today = new Date().toDateString() === at.toDateString(); return (today ? "" : at.toLocaleDateString(Qt.locale(), Locale.ShortFormat) + " ") + bells.written(at.getHours() * 60 + at.getMinutes()) }
        const open = one => apps.has(one.entry) ? [{ label: qsTr("Open %1").arg(apps.about(one.entry).name || one.app), sign: "open", run: () => wantsApp(one.entry) }] : []
        return [
            ...(list.length ? [] : [{ kind: "says", label: qsTr("No messages"), sign: "bell" }]),
            ...list.map(one => ({ label: one.title, about: one.text, icon: one.icon || "dialog-information", says: came(one),
                run: () => ask({ title: one.title, text: one.text, icon: one.icon, choices: [...open(one), { label: qsTr("Take it away"), sign: "bin", run: () => inbox.withdraw(one.id) }, { label: qsTr("Leave it as it is"), sign: "close" }] }) })),
            ...(list.length > 1 ? [{ label: qsTr("Take all away"), sign: "bin", run: () => inbox.clear() }] : []),
            { kind: "head", label: qsTr("What apps have to say") },
            { label: qsTr("When something comes"), sign: "film", says: "", about: showing[device.messages] || showing.film,
              run: () => ask({ title: qsTr("When something comes"), text: qsTr("All of it is kept here. What is urgent is always shown."), choices: Object.keys(showing).map(when => ({ kind: "choice", label: showing[when], value: when === device.messages, run: () => device.messages = when })) }) },
            { kind: "says", label: qsTr("It is kept until this device is turned off or restarted, and not written down anywhere.") }]
    }
    // docs/PRIVACY.md has more on each, and where it is written in the system.
    function privacyLines() {
        const asks = (label, sign, about) => ({ kind: "says", label: label, sign: sign, about: about })
        return [
            { kind: "says", sign: "check", label: qsTr("The makers of Crumpet OS learn nothing about you"), about: qsTr("There is no account, and nothing is reported about how you use this device or what goes wrong on it.") },
            { kind: "head", label: qsTr("What it asks for by itself") },
            { label: qsTr("Automatic updates"), sign: "update", says: device.automatic ? ways[device.automatic] : "", about: device.automatic === "off" ? "" : device.added.length ? qsTr("Once a day, from GitHub, and what you added from Arch Linux.") : qsTr("Once a day, from GitHub."), run: () => show("system") },
            ...(network.canAsk ? [{ kind: "switch", label: qsTr("Is there internet?"), sign: "wifi-3", about: qsTr("Every few minutes, from Arch Linux, which this system is made from."), value: network.asks, run: () => network.asks = !network.asks }] : []),
            asks(qsTr("What time is it?"), "clock", qsTr("About every half hour, from time servers that volunteers run. With a wrong clock, websites and updates stop working.")),
            asks(qsTr("The weather"), "globe", qsTr("Only after you chose a place. The Norwegian weather service learns the place to about a kilometre.")),
            asks(qsTr("Radio and podcasts"), "music", qsTr("Only after you open them. The list of stations, which volunteers run, learns the country and what you look for. The list of podcasts comes from GitHub and learns neither. A station or a podcast sees that you listen.")),
            asks(qsTr("Find something"), "search", qsTr("Only what you want to look for, and only after you chose where. YouTube, Crumpet Market or the search engine of Crumpet Browser gets the words.")),
            asks(qsTr("Your backups"), "backup", qsTr("Only to a place that you connected in Backup. They are locked with your code before they leave.")),
            ...(listen.able ? [{ kind: "switch", label: qsTr("Understand what you say"), sign: "microphone", value: listen.ready || listen.got >= 0,
                about: listen.got === 100 ? qsTr("The TV is finding out whether it can listen.") : listen.got >= 0 ? qsTr("Downloading: %1%").arg(listen.got) : listen.ready ? qsTr("The TV listens only while “Find something” shows it. What you say stays on this TV.") : listen.weak ? qsTr("This TV was too slow the last time. It can try again without a new download.") : qsTr("A download of %1 MB from %2. What you say stays on this TV.").arg(listen.size).arg(listen.from),
                run: () => listen.ready || listen.got >= 0 ? listen.forget() : listen.get() }] : []),
            ...(listen.weak ? [{ label: qsTr("Erase the download"), sign: "bin", run: () => { listen.offered = true; listen.forget() } }] : []),
            { kind: "says", sign: "info", label: qsTr("Whoever is asked sees your internet address"), about: qsTr("That is so with everything on the internet.") },
            { kind: "head", label: qsTr("Apps") },
            { kind: "says", label: qsTr("Every app decides itself what it sends"), about: qsTr("Crumpet Market and Crumpet Browser each have a page about it in their own settings.") }]
    }
    function eraseLine() {
        return { label: qsTr("Erase this device"), sign: "bin", danger: true, about: qsTr("For a fresh start, or before you give it away."), says: device.erasing ? qsTr("One moment") : "",
        run: () => device.erasing || ask({ title: qsTr("Erase this device?"),
            text: qsTr("All files, apps, accounts and settings on this device are erased. This cannot be undone."),
            choices: [{ label: qsTr("Leave it as it is") }, { label: qsTr("Erase everything"), sign: "bin", danger: true, about: qsTr("The device restarts at once."), run: () => device.eraseEverything() }] }) }
    }
    readonly property var ways: ({ install: qsTr("Installed"), look: qsTr("Only looked for"), off: qsTr("Off") })
    // Somebody looked here for whom to ask, and gave up before seeing the app.
    function helpLines() {
        return [
            { kind: "go", label: qsTr("Open Help"), about: qsTr("What to do when something does not work. The answers are on this device."), sign: "question", run: () => wantsHelp() },
            { kind: "head", label: qsTr("Ask a person") },
            { kind: "says", label: qsTr("There is no number to call"), about: qsTr("You can write to github.com/OnCrumpet/Crumpet-OS/issues, from a phone or a computer. You need a free account there, and everyone can read what is written."), sign: "people" },
            { kind: "says", label: device.version, about: qsTr("They will want to know this."), sign: "info" }]
    }
    function systemLines() {
        const lines = [{ kind: "says", label: device.version, sign: "info" }]
        // An update that begins now would stop it.
        if (device.erasing) return [...lines, eraseLine()]
        // What only takes a while can be stood on, or the remote would move on to the next line.
        const states = {
            idle: { label: qsTr("Look for an update"), about: device.updateSays || device.looked, run: () => device.checkForUpdate() },
            busy: { label: qsTr("The system is being changed"), about: qsTr("This can be an update that comes by itself. Nothing restarts without you.") },
            checking: { label: qsTr("Looking for an update") },
            available: { label: qsTr("Install version %1").arg(device.updateVersion), about: qsTr("You can go on watching. It starts with the next restart."), run: () => device.installUpdate() },
            installing: { label: device.updateVersion ? qsTr("Installing version %1").arg(device.updateVersion) : qsTr("Changing the system"), says: device.updateDone + "%" },
            restart: { label: qsTr("Restart into version %1").arg(device.updateVersion), about: qsTr("If it does not work, this device goes back by itself."),
                // It comes to where the remote waits, so a second OK may have been meant for something else.
                run: () => ask({ title: qsTr("Restart now?"), choices: [{ label: qsTr("Later") }, { label: qsTr("Restart"), sign: "restart", run: () => device.restart() }] }) },
            failed: { label: qsTr("Try again"), about: device.updateSays, run: () => device.checkForUpdate() }
        }
        if (states[device.update]) lines.push(Object.assign({ sign: "update" }, states[device.update]))
        if (device.update === "none") return lines
        const added = [...device.added] // A copy, or the button would take what the system says by then.
        if (device.heldBack && device.update !== "installing")
            lines.push({ label: qsTr("Version %1 is held back").arg(device.heldBack), sign: "warning",
                about: device.added.length ? qsTr("It does not go together with %1.").arg(device.added.join(", ")) : qsTr("It does not go together with the changes to this system."),
                run: () => ask({ title: qsTr("Version %1 is held back").arg(device.heldBack), text: qsTr("Your files stay, whatever you choose."),
                    choices: [{ label: qsTr("Leave it as it is") },
                        ...(device.knowsWhich ? [{ label: added.length > 1 ? qsTr("Remove them and update") : qsTr("Remove it and update"), sign: "update", about: added.join(", "), run: () => device.updateWithout(added) }] : []),
                        { label: qsTr("Go back to the tested system"), about: qsTr("Takes away everything that was added."), sign: "restart", run: () => device.useTested() }] }) })
        lines.push({ label: qsTr("Automatic updates"), sign: "clock", says: ways[device.automatic] || "", run: () => ask({ title: qsTr("Automatic updates"), choices: [
            { label: qsTr("Install them"), kind: "choice", value: device.automatic === "install", about: qsTr("They start with the next restart. Not on a metered network, on a battery, or while something plays."), run: () => device.automatic = "install" },
            { label: qsTr("Only look for them"), kind: "choice", value: device.automatic === "look", about: qsTr("You decide here when to install one."), run: () => device.automatic = "look" },
            { label: qsTr("Neither"), kind: "choice", value: device.automatic === "off", about: qsTr("This device then gets no fixes unless you look for them."), run: () => device.automatic = "off" }] }) })
        if (systemPin.can) lines.push({ kind: "switch", label: qsTr("Ask for a PIN before the system is changed"), sign: "lock", value: systemPin.on,
            about: systemPin.on ? qsTr("Also before everything is erased.") : qsTr("Without one, whoever has the remote can change or erase the system, and so can a program."),
            run: () => systemPin.on ? endsPin() : wantsPin(null) })
        if (systemPin.can && systemPin.on) lines.push({ label: qsTr("Change the PIN of the system"), sign: "keyboard", run: () => changesPin() })
        const still = device.update === "busy" || device.update === "installing"
        const older = family.children.length ? " " + qsTr("An older version may not know children's profiles. Nothing would then hold the children back.") : ""
        if (device.previous && !still)
            lines.push({ label: qsTr("Go back to the version before"), sign: "restart", about: qsTr("Version %1. Your files stay").arg(device.previous),
                run: () => ask(device.trial ? { title: qsTr("Go back to the version before?"), text: qsTr("This version is new here and still being checked. Try again in a few minutes."), choices: [{ label: qsTr("All right") }] }
                    : { title: qsTr("Go back to the version before?"), text: qsTr("Version %1 starts with the next restart. Your files stay.").arg(device.previous) + older,
                        choices: [{ label: qsTr("Leave it as it is") }, { label: qsTr("Go back"), sign: "restart", run: () => device.goBackAVersion() }] }) })
        lines.push({ kind: "says", label: qsTr("Packages of your own"), sign: "plus", about: qsTr("In the terminal, crumpet-os-update add PACKAGE adds one from Arch Linux, which is there after the next restart. “%1” under “%2” brings the terminal.").arg(qsTr("Show system tools")).arg(qsTr("Home screen")) })
        lines.push(...oldLines(still))
        if (!still) lines.push(eraseLine())
        return lines
    }
    // The system that this one was installed from, for as long as it is there.
    function size(bytes) { return qsTr("%1 GB").arg(Number(Math.round(bytes / 1e9)).toLocaleString(Qt.locale(), "f", 0)) }
    function oldLines(still) {
        const old = oldSystem, name = old.name
        if (old.state) return [{ sign: "folder", label: qsTr("Your files move to the room of the old system"), says: old.state === "moving" ? old.percent + "%" : "",
            about: old.state === "moving" ? qsTr("You can go on using everything, and also turn the device off.") : old.percent < 100 ? qsTr("They go on after the next restart.") : qsTr("After the next restart they have all of it.") }]
        if (!name) return []
        const copying = old.busy === "copy", going = old.busy === "remove"
        const lines = [{ kind: "head", label: qsTr("The system from before") }]
        if (old.readable) lines.push({ label: qsTr("Bring over the files from %1").arg(name), sign: "folder", says: copying ? old.percent + "%" : "",
            about: copying ? qsTr("You can go on using everything.") : old.copied ? qsTr("This was done once. Again, they go into another folder.") : qsTr("Documents, pictures and everything else in its personal folders. Hidden files, such as settings of apps, are left out."),
            run: () => { if (!old.busy) bringOver(false) } })
        // While the system is being changed, the list of partitions is not to be touched.
        if (!still) lines.push({ label: qsTr("Remove %1 and use its room").arg(name), sign: "bin", danger: true, says: !going ? "" : old.percent ? old.percent + "%" : qsTr("One moment"),
            about: old.why === "room" ? qsTr("Your files here need more room than it would leave. Delete some first.") : old.why ? qsTr("This only works from an installer, as its room is not next to your files.") : qsTr("That makes room for %1 in all.").arg(size(old.gets)),
            run: () => { if (!old.busy && !old.why) removeOld() } })
        return lines
    }
    function bringOver(again) {
        if (!oldSystem.encrypted) { oldSystem.copy(""); return }
        type({ topic: "old", title: again ? qsTr("That did not work. The passphrase of %1 again").arg(oldSystem.name) : qsTr("The passphrase that %1 asks for when it starts").arg(oldSystem.name),
               secret: true, least: 1, finish: qsTr("Done"), done: words => oldSystem.copy(words) })
    }
    function removeOld() {
        const name = oldSystem.name
        ask({ title: qsTr("Remove %1?").arg(name),
            text: (oldSystem.copied ? qsTr("Everything that is still in it is erased, also what was added there since you brought the files over. This cannot be undone.")
                : qsTr("Its files were not brought over yet. They and everything else in it are erased. This cannot be undone.")) + " " + qsTr("Leave the device plugged in until your files have moved."),
            choices: [{ label: qsTr("Leave it as it is") },
                ...(oldSystem.copied || !oldSystem.readable ? [] : [{ label: qsTr("Bring over its files first"), sign: "folder", run: () => bringOver(false) }]),
                { label: qsTr("Remove it"), sign: "bin", danger: true, run: () => oldSystem.remove() }] })
    }
    Connections {
        target: oldSystem
        function onCame(folder) { page.tell(qsTr("The files are here"), qsTr("They are in the folder “%1”. Look through them before you remove the old system.").arg(folder)) }
        function onCouldNot(what, why, detail) {
            if (why === "passphrase") { if (page.visible && !page.typing) { page.bringOver(true); return } }
            const reasons = { full: qsTr("They need %1, and there is room for %2.").arg(page.size(detail.needs || 0)).arg(page.size(detail.free || 0)), empty: qsTr("There are no files of people in it."),
                read: qsTr("Its files cannot be read from here. Start it once more and copy them to a USB drive."), used: qsTr("Something still uses it. Restart the device and try again."),
                busy: qsTr("The system is being changed. Try again when that is done."), asked: qsTr("This needs the PIN, from someone at the device.") }
            page.tell(what === "copy" ? qsTr("The files did not come over") : qsTr("The old system was not removed"), reasons[why] || (what === "copy" ? qsTr("Nothing was lost. Try again after a restart.") : qsTr("Try again after a restart.")))
        }
    }
    Timer { interval: 5000; repeat: true; running: page.watching && oldSystem.state !== ""; onTriggered: oldSystem.look() }

    Connections {
        target: device
        function onWentBack() {
            // Its line is gone, and the remote would be on the one that erases.
            if (page.section === "system") right.toFirst()
            if (page.visible && !page.typing && windows.atHome) page.ask({ title: qsTr("Restart now?"), text: qsTr("The version before starts then."), choices: [{ label: qsTr("Later") }, { label: qsTr("Restart"), sign: "restart", run: () => device.restart() }] })
        }
    }
    Connections {
        target: sharper
        function onCouldNot() { page.tell(qsTr("Sharper video"), page.videoDid.broken) }
        function onCouldNotKeep() { page.tell(qsTr("That did not work"), qsTr("This could not be kept. The storage may be full.")) }
    }
    Connections {
        target: network
        function onCouldNotJoin(name, why, wrongPassword) {
            // In the middle of typing something else, or in an app.
            if (!page.visible || page.typing || !windows.atHome) { page.tell(qsTr("%1 could not be joined").arg(name), why); return }
            if (wrongPassword) page.join(name, true)
            else page.ask({ title: qsTr("%1 could not be joined").arg(name), text: why, choices: [{ label: qsTr("All right") }] })
        }
    }
    Connections {
        target: bluetooth
        function onAsks(kind, name, code) {
            page.takeBack("bluetooth")
            // In an app, or with something else being typed, there is nobody to answer.
            if (kind && (!page.visible || page.typing || !windows.atHome)) bluetooth.answer("")
            else if (kind === "same") page.ask({ topic: "bluetooth", title: qsTr("Does %1 show %2?").arg(name).arg(code), no: () => bluetooth.answer(""), choices: [
                { label: qsTr("Yes, connect"), sign: "check", run: () => bluetooth.answer("yes") }, { label: qsTr("No"), sign: "close", run: () => bluetooth.answer("") }] })
            else if (kind === "type") page.ask({ topic: "bluetooth", title: code, text: qsTr("Type this on %1, then press Enter there. It waits half a minute.").arg(name), no: () => bluetooth.giveUp(), choices: [
                { label: qsTr("Stop connecting"), sign: "close", run: () => bluetooth.giveUp() }] })
            else if (kind === "code") page.type({ topic: "bluetooth", title: qsTr("The code of %1. It is on its screen or in its manual, often 0000").arg(name), least: 1, digits: true, finish: qsTr("Done"),
                no: () => bluetooth.answer(""), done: code => bluetooth.answer(code) })
        }
        function onCouldNotConnect(name, why) {
            if (!page.visible || page.typing || !windows.atHome) page.tell(qsTr("%1 did not connect").arg(name), why)
            else page.ask({ title: qsTr("%1 did not connect").arg(name), text: why, choices: [{ label: qsTr("All right") }] })
        }
    }
    readonly property bool searching: visible && section === "bluetooth" && windows.atHome
    onSearchingChanged: bluetooth.look(searching)
    onVisibleChanged: if (!visible) { bluetooth.answer(""); childrenPages.reset() }   // The question went with the page.
    // Nothing says when a new version has been checked.
    Timer { interval: 20000; repeat: true; running: page.visible && page.section === "system" && device.trial; onTriggered: device.readSystem() }
    // How the last video did, also right after coming back from it.
    Timer { interval: 5000; repeat: true; triggeredOnStart: true; running: page.visible && page.section === "picture" && windows.atHome; onTriggered: sharper.look() }
    // Networks come and go. While they are on the screen, look again now and then.
    Timer { interval: 15000; repeat: true; running: page.visible && page.section === "network"; onTriggered: network.look() }

    Words { anchors { left: parent.left; leftMargin: Look.side } y: 76 * Look.u; text: qsTr("Settings"); font { pixelSize: 56 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
    Words { anchors { right: parent.right; rightMargin: Look.side } y: 90 * Look.u; text: device.time; font { pixelSize: 36 * Look.u; weight: Font.DemiBold } }
    Lines {
        id: left
        anchors { left: parent.left; leftMargin: Look.side }
        y: 196 * Look.u
        width: Math.min(480 * Look.u, (page.width - 2 * Look.side) * 0.38)
        height: parent.height - y - 60 * Look.u
        list: page.sections
        onCurrentIndexChanged: if (activeFocus && currentIndex >= 0) { page.section = page.sections[currentIndex].name; page.inside = ""; page.trail = []; childrenPages.reset(); right.toFirst(); page.opened() }
        onBack: page.back()
        Keys.onRightPressed: if (!place.rightToLeft) right.enter()
        Keys.onLeftPressed: if (place.rightToLeft) right.enter()
        Keys.onReturnPressed: right.enter()
        Keys.onEnterPressed: right.enter()
        Keys.onSelectPressed: right.enter()
        // The section one is in stays marked while the remote is on the right.
        Rectangle {
            visible: !left.activeFocus && left.currentItem !== null
            parent: left.contentItem
            y: left.currentItem ? left.currentItem.y + 14 * Look.u : 0
            width: 5 * Look.u
            x: place.rightToLeft ? left.width - width : 0
            height: left.currentItem ? left.currentItem.height - 28 * Look.u : 0
            radius: width / 2
            color: Look.accent
        }
    }
    Lines {
        id: right
        focus: true
        readonly property string spokenTitle: (page.sections.find(s => s.name === page.section) || { label: "" }).label
        anchors { left: left.right; leftMargin: 56 * Look.u; right: parent.right; rightMargin: Look.side; top: left.top; bottom: left.bottom }
        list: page.lines
        function enter() { if (list.some(stops)) { toFirst(); forceActiveFocus() } }
        /// Without anything to choose, nothing would show where the remote is.
        function look() { if (activeFocus && !list.some(stops)) left.forceActiveFocus() }
        onListChanged: Qt.callLater(look)
        onBack: {
            if (page.inside) page.up(false)
            else if (page.section === "children" && childrenPages.back()) return
            else left.forceActiveFocus()
        }
        function sideways(event, out) {
            const line = list[currentIndex]
            if (!out || line && line.kind === "slider") event.accepted = false
            else back()
        }
        Keys.onLeftPressed: event => sideways(event, !place.rightToLeft)
        Keys.onRightPressed: event => sideways(event, place.rightToLeft)
    }
}
