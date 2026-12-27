// Not called Ask: the phone has a file of that name, and there this one would be taken instead of it.
// One sentence instead of a way through apps: "a cooking show", "play some jazz", "open the radio". What it
// means is worked out on this device (src/ask.h). Whoever is not sure of it says where to look, and only
// then does a website get the words.
import QtQuick

QtObject {
    id: page
    signal type(var what)              // for the keyboard on the screen
    signal speak(var what)             // for the page that listens
    signal choose(var what)            // for the sheet with a few choices
    signal placeWanted(string name)    // a page of the settings
    signal tell(string title)
    property var places: []            // {id, name}
    readonly property string browser: "io.github.oncrumpet.browser"
    readonly property string radio: "io.github.oncrumpet.radio"
    readonly property string market: "io.github.oncrumpet.market"

    readonly property string examples: qsTr("For example: a cooking show, play some jazz, open the weather.")
    /// By voice where this TV can hear, otherwise typed.
    function begin() {
        if (!sound.hears || !listen.able) { write(); return }
        if (listen.ready) { speak({ about: examples, hint: examples, done: words => asked(words), types: () => write() }); return }
        // Somebody wanted it, and the TV was turned off on the way.
        if (listen.begun) listen.get()
        if (listen.offered || listen.got >= 0) { write(); return }
        const offer = run => () => { listen.offered = true; run(); write() }
        if (listen.weak) {
            choose({ title: qsTr("This TV was too slow to understand speech"),
                     text: qsTr("It may only have been busy. The download is still here, so it can try again."),
                     choices: [{ label: qsTr("Try again"), sign: "microphone", about: qsTr("Until it is done, you can type."), run: offer(() => listen.get()) },
                               { label: qsTr("Type it"), sign: "keyboard", about: qsTr("It can be tried later in Settings, under Privacy."), run: offer(() => {}) },
                               { label: qsTr("Erase the download"), sign: "bin", run: offer(() => listen.forget()) }] })
            return
        }
        choose({ title: qsTr("This TV can listen to you"),
                 text: qsTr("What you say stays on this TV. To understand it, the TV needs one download of %1 MB from %2.").arg(listen.size).arg(listen.from),
                 choices: [{ label: qsTr("Download"), sign: "microphone", about: qsTr("Until it is here, you can type."), run: offer(() => listen.get()) },
                           { label: qsTr("Not now"), sign: "keyboard", about: qsTr("It can be had later in Settings, under Privacy."), run: offer(() => {}) }] })
    }
    /// `before`: what was typed the last time, to change it.
    function write(before) {
        const phone = apps.about("io.github.oncrumpet.remote").name
        const waits = listen.got >= 0 // The note that it can listen now is gone after a moment. Here it stays.
        type({ title: qsTr("What do you feel like?"),
               about: () => waits && listen.ready ? qsTr("The TV can listen now") + "\n" + qsTr("Choose “Find something” and say it.") : (listen.got === 100 ? qsTr("The TV is finding out whether it can listen.") + "\n"
                              : listen.got >= 0 ? qsTr("The TV cannot listen yet. The download is at %1%.").arg(listen.got) + "\n" : "") + examples
                   + (phone ? "\n" + qsTr("Or say it to a phone: connect it in “%1”, then speak on its page for typing.").arg(phone) : ""),
               finish: qsTr("Find"), least: 1, capital: true, leads: true, text: before || "", likely: typed => Array.from(asker.likely(typed, all())), done: sentence => asked(sentence) })
    }
    function all() { return [...apps.home, ...apps.others, ...(device.showTools ? apps.tools : [])].map(app => ({ id: app.id, name: app.name })) }
    function asked(sentence) {
        const found = Array.from(asker.answers(sentence, all(), places))
        if (!found.length) { tell(qsTr("Nothing here can look for “%1”").arg(sentence.trim())); return }
        if (found[0].sure) { go(found[0]); return }
        // Only when one of them would send it somewhere.
        const sends = found.find(one => ["video", "web"].includes(one.does) && one.words)
        // The very words that would go out, without "please play".
        const title = sends ? sends.words : sentence.trim()
        choose({ title: "“" + title + "”", text: sends ? qsTr("Nothing was sent yet. Where do you want to look?") : "",
                 choices: [...found.map(one => Object.assign(shown(one, title), { run: () => go(one) })),
                           { label: qsTr("Change the words"), sign: "keyboard", run: () => write(sentence.trim()) }] })
    }
    /// Where other words than those in the title would go out, they are shown.
    function shown(one, title) {
        const other = one.words !== title ? "“" + one.words + "”" : ""
        switch (one.does) {
        case "video": return !one.words ? { label: qsTr("Open %1").arg("YouTube"), sign: "film" } : { label: qsTr("On YouTube"), sign: "film", about: other || qsTr("%1 gets these words.").arg("YouTube") }
        case "web": return { label: qsTr("On the web"), sign: "globe", about: other ? other + " · " + asker.webHost() : qsTr("%1 gets these words.").arg(asker.webHost()) }
        case "site": return { label: qsTr("Open %1").arg(one.words.replace(/^https?:\/\//i, "")), sign: "globe" }
        case "market": return { label: qsTr("In Crumpet Market"), sign: "market", about: qsTr("Apps and games: %1").arg(one.words) }
        case "radio": return { label: qsTr("On the radio"), sign: "music", about: qsTr("Stations with this, from your country.") }
        case "place": return { label: (places.find(place => place.id === one.id) || { name: "" }).name, sign: "settings", about: one.id ? qsTr("In Settings") : "" }
        default: { const app = apps.about(one.id); return { label: qsTr("Open %1").arg(app.name), sign: "open", about: app.about || "" } }
        }
    }
    function go(one) {
        const id = one.does === "app" ? one.id : one.does === "radio" ? radio : one.does === "market" ? market : ""
        const open = id ? windows.windowOf(id) : ""
        const site = (address, name, sign) => apps.startWith(browser, address, { name: name, sign: sign })
        if (one.does === "place") placeWanted(one.id)
        // The browser comes to the front by itself, also when it is open already.
        else if (one.does === "video") site(asker.videoAddress(one.words), "YouTube", "film")
        else if (one.does === "web") site(asker.webAddress(one.words), asker.webHost(), "globe")
        else if (one.does === "site") site(one.words, one.words.replace(/^https?:\/\//i, ""), "globe")
        else {
            if (one.does === "radio") apps.startWith(radio, "radio://" + one.id)
            else if (one.does === "market") apps.seekInMarket(one.words)
            else if (!open) apps.start(one.id)
            if (open) windows.goTo(open)
        }
    }
}
