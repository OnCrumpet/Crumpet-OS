// The first thing a person sees on a new device, and the place to change it later or erase it all.
// Everything works with the arrows, OK and Back of a remote.
//
//   crumpet-device            the menu
//   crumpet-device --welcome  one page after the other, on the first start
import QtQuick
import QtQuick.Window
import "words.js" as Words

Window {
    id: root
    visible: true
    visibility: Window.FullScreen
    color: "#0b0d12"
    title: say("setup")

    readonly property real u: height / 1080
    readonly property bool welcome: Qt.application.arguments.includes("--welcome")
    readonly property var steps: ["language", "internet", "country", "sound", "ready"]
    property string page: welcome ? "" : "menu"
    property string problem: ""

    property string language: "en"
    property string startedIn: ""           // the language of what is running now
    property string wanted: ""              // the one that was chosen, as systemd writes it
    property bool trying: false             // from a stick that keeps nothing, see tools/try-stick.sh
    property var locales: []                // what the system has, such as fr_CA.UTF-8
    property var zones: []                  // { country, name, comment }
    property var countryNames: ({})
    property string zone: ""
    property string country: ""
    property var times: ({})
    property var outputs: []
    property string output: ""
    property var network: null
    property bool saving: false             // a second press meanwhile would land on the next page

    LayoutMirroring.enabled: language === "ar"
    LayoutMirroring.childrenInherit: true

    function say(key, value) {
        const text = Words.say(key, language)
        return value === undefined ? text : text.replace("%1", () => value)
    }

    // --- What is there now

    readonly property var languageNames: ({
        en: "English", fr: "Français", es: "Español", ar: "العربية", de: "Deutsch", hi: "हिन्दी", it: "Italiano",
        ja: "日本語", ko: "한국어", pt: "Português", ru: "Русский", zh: "中文"
    })
    readonly property var usualPlace: ({
        en: "US", fr: "FR", es: "ES", ar: "EG", de: "DE", hi: "IN", it: "IT", ja: "JP", ko: "KR", pt: "BR", ru: "RU", zh: "CN"
    })
    readonly property var languages: Object.keys(languageNames).filter(l => locales.some(n => n.startsWith(l + "_")))

    Run { id: shell }
    Component.onCompleted: {
        shell.run("localectl list-locales; echo ---; localectl status | sed -n 's/.*LANG=//p'; echo ---; " +
                  "timedatectl show -P Timezone; echo ---; cat /usr/share/zoneinfo/iso3166.tab; echo ---; cat /usr/share/zoneinfo/zone.tab; echo ---; cat /proc/cmdline", (code, out) => {
            const [has, lang, now, names, places, startedWith] = out.split("---\n")
            locales = has.split("\n").filter(n => /^[a-z]{2}_[A-Z]{2}\.(UTF-8|utf8)$/.test(n)).map(n => n.replace("utf8", "UTF-8"))
            trying = startedWith.split(" ").includes("crumpet.try")
            startedIn = wanted = lang.trim()
            if (Words.order.includes(spoken(startedIn))) language = spoken(startedIn)
            zone = now.trim()
            const rows = text => text.split("\n").filter(l => l && l[0] !== "#").map(l => l.split("\t"))
            const known = {}
            for (const [code, name] of rows(names)) known[code] = name
            countryNames = known
            zones = rows(places).map(([code, , name, comment]) => ({ country: code, name: name, comment: comment ?? "" }))
            country = zones.find(z => z.name === zone)?.country ?? ""
            if (welcome) page = languages.length > 1 ? "language" : "internet"
        })
        lookForSound()
    }

    // --- Going from page to page

    function after(step) {
        problem = ""
        page = welcome ? steps[steps.indexOf(step) + 1] : "menu"
    }
    function back() {
        problem = ""
        const before = { password: "internet", city: "country", sure: "erase", erase: "menu" }[page]
        if (page === "joining" || page === "erasing" || page === "") return
        if (before) page = before
        else if (page === "menu") Qt.quit()
        else if (!welcome) page = "menu"
        else {
            const at = steps.indexOf(page) - 1
            if (at > 0 || at === 0 && languages.length > 1) page = steps[at]
        }
    }

    // --- Saving

    // systemd's services do it, and ask for no password.
    function save(command, then) {
        saving = true
        shell.run(command, (code, out) => {
            saving = false
            code === 0 ? then(out) : problem = say("notSaved")
        })
    }
    function localeFor(code) {
        for (const place of [country, usualPlace[code]])
            if (locales.includes(`${code}_${place}.UTF-8`)) return `${code}_${place}.UTF-8`
        return locales.find(n => n.startsWith(code + "_")) ?? ""
    }
    function saveLanguage(code, then) {
        const name = localeFor(code)
        if (!name || name === wanted) { then(); return }
        save("localectl set-locale " + shell.quoted("LANG=" + name), () => { wanted = name; then() })
    }
    function saveZone(name) {
        // Bigscreen's clock looks at the time zone only when it starts.
        save("timedatectl set-timezone " + shell.quoted(name) + " && { systemctl --user --no-block try-restart plasma-plasmashell; true; }", () => {
            zone = name
            // The place decides how a date and a price look in that language.
            if (languages.length > 1) saveLanguage(language, () => after("country"))
            else after("country")
        })
    }
    function chooseCountry(code) {
        country = code
        const its = zones.filter(z => z.country === code)
        if (its.length === 1) { saveZone(its[0].name); return }
        save("for z in " + its.map(z => shell.quoted(z.name)).join(" ") + "; do echo \"$z $(TZ=$z date +%H:%M)\"; done", out => {
            const now = {}
            for (const line of out.trim().split("\n")) now[line.split(" ")[0]] = line.split(" ")[1]
            times = now
            page = "city"
        })
    }
    function lookForSound() {
        shell.run("pactl get-default-sink; pactl -f json list sinks", (code, out) => {
            const at = out.indexOf("\n")
            output = out.slice(0, at)
            try { outputs = JSON.parse(out.slice(at)).map(s => ({ name: s.name, text: s.description })).filter(s => s.name !== "auto_null") }
            catch (e) { outputs = [] }
        })
    }
    function useSound(name) {
        shell.run("pactl set-default-sink " + shell.quoted(name) + " && pactl set-sink-mute " + shell.quoted(name) + " 0 && " +
                  "pw-play /usr/share/sounds/freedesktop/stereo/complete.oga", code => { problem = code === 0 ? "" : say("notSaved") })
        output = name
    }
    function choose(network) {
        root.network = network
        if (network.name === networks.joined) { after("internet"); return }
        if (networks.needsName(network)) { problem = say("needsName"); return }
        if (network.known || networks.open(network)) join("")
        else { problem = ""; field.clear(); page = "password" } // After a wrong one it stays, to be corrected.
    }
    function join(password) {
        problem = ""
        page = "joining"
        networks.join(network, password)
    }
    function finish() {
        shell.run("mkdir -p ~/.config && touch ~/.config/crumpet-welcome-done" + (needsRestart ? " && systemctl reboot" : ""), () => { if (!needsRestart) Qt.quit() })
    }
    function eraseAll() {
        page = "erasing"
        shell.run("crumpet-os-reset --erase-everything", code => {
            if (code === 0) return
            page = "menu"
            problem = say(code === 1 ? "eraseWait" : "eraseFailed")
        })
    }
    // Without a language set, as on a new device, everything is in English.
    function spoken(name) { return /^[a-z]{2}_/.test(name) ? name.slice(0, 2) : "en" }
    readonly property bool needsRestart: !trying && spoken(wanted) !== spoken(startedIn)

    Networks {
        id: networks
        visible: page === "internet"
        onSuccess: if (page === "joining") after("internet")
        onFailure: if (page === "joining") {
            page = networks.open(root.network) ? "internet" : "password"
            problem = say("failed")
        }
    }

    // --- What each page shows

    readonly property var pages: ({
        "menu": { title: say("setup") },
        "language": { title: welcome ? say("welcome") : say("language"), help: welcome ? say("useArrows") : "" },
        "internet": {
            title: say("internet"),
            help: networks.cable ? say("cable") : networks.joined ? say("connected", networks.joined)
                : !networks.wifi ? say("noWifi") : networks.found.length ? "" : say("looking")
        },
        "password": { title: say("password", network?.name ?? "") },
        "joining": { title: say("connecting", network?.name ?? "") },
        "country": { title: say("country"), help: say("countryHelp") },
        "city": { title: say("city") },
        "sound": { title: say("sound"), help: outputs.length ? say("soundHelp") : say("noSound") },
        "ready": { title: say("ready"), help: say("readyHelp") },
        "erase": { title: say("eraseTitle"), help: say("eraseHelp") },
        "sure": { title: say("sure"), help: say("eraseHelp") },
        "erasing": { title: say("erasing") }
    })
    // Qt knows a country's name only in the languages spoken there. The rest are in English.
    function countryName(code) {
        if (code === "US") return say("unitedStates")
        const local = Qt.locale(language + "_" + code)
        return local.name === language + "_" + code ? local.nativeTerritoryName : countryNames[code]
    }
    function bars(signal) { return signal > 75 ? "●●●●" : signal > 50 ? "●●●○" : signal > 25 ? "●●○○" : "●○○○" }
    readonly property var choices: {
        const on = say("next"), skip = say("skip")
        switch (page) {
        case "menu": return [
            ...(languages.length > 1 ? [{ text: say("language"), note: languageNames[language], act: () => page = "language" }] : []),
            { text: "Wi-Fi", note: networks.joined, act: () => page = "internet" },
            { text: say("zone"), note: zone.split("/").pop().replace(/_/g, " "), act: () => page = "country" },
            { text: say("sound"), act: () => { lookForSound(); page = "sound" } },
            ...(trying ? [] : [{ text: say("erase"), act: () => { problem = ""; page = "erase" } }]),
            needsRestart ? { text: say("restart"), act: finish } : { text: say("close"), act: Qt.quit }]
        case "language": return languages.map(l => ({ text: languageNames[l], first: l === language, act: () => {
            language = l
            saveLanguage(l, () => after("language"))
        } }))
        case "internet": {
            const online = networks.cable || networks.joined !== ""
            return [
                ...(welcome && online ? [{ text: on, first: true, act: () => after("internet") }] : []),
                ...networks.found.map(n => ({ text: n.name, mark: n.name === networks.joined, note: bars(n.signal), act: () => choose(n) })),
                ...(welcome && !online ? [{ text: skip, act: () => after("internet") }] : []),
                ...(!welcome ? [{ text: say("close"), act: back }] : [])]
        }
        case "country": {
            const all = [...new Set(zones.map(z => z.country))].map(c => ({
                code: c, text: countryName(c), mark: !welcome && c === country, first: c === country, act: () => chooseCountry(c)
            })).sort((a, b) => a.text.localeCompare(b.text))
            // Where Crumpet OS is used first. Everyone else finds theirs by the alphabet.
            const near = ["CA", "US"].map(c => all.find(a => a.code === c)).filter(a => a)
            return [...near, ...all.filter(a => !near.includes(a))]
        }
        case "city": return zones.filter(z => z.country === country).map(z => ({
            text: z.name.split("/").slice(1).reverse().join(", ").replace(/_/g, " "),
            note: times[z.name] ?? "", first: z.name === zone, act: () => saveZone(z.name)
        }))
        case "sound": return [
            ...outputs.map(o => ({ text: o.text, mark: o.name === output, act: () => useSound(o.name) })),
            { text: welcome ? on : say("close"), act: () => after("sound") }]
        case "ready": return [{ text: needsRestart ? say("restart") : say("start"), act: finish }]
        // What does no harm is highlighted first, both times.
        case "erase": return [{ text: say("keep"), act: back }, { text: say("erase"), act: () => page = "sure" }]
        case "sure": return [{ text: say("keep"), act: () => page = "menu" }, { text: say("eraseYes"), act: eraseAll }]
        }
        return []
    }
    onPageChanged: {
        if (page === "password") field.forceActiveFocus()
        else { list.model = []; list.choices = Qt.binding(() => root.choices); list.forceActiveFocus() }
    }

    Item {
        anchors { fill: parent; leftMargin: 110 * u; rightMargin: 110 * u; topMargin: 80 * u; bottomMargin: 70 * u }
        Keys.onPressed: event => {
            if (![Qt.Key_Escape, Qt.Key_Back, Qt.Key_Backspace].includes(event.key)) return
            event.accepted = true
            if (!event.isAutoRepeat) back()
        }

        Column {
            id: words
            anchors { left: parent.left; top: parent.top; topMargin: 40 * u }
            width: parent.width * (page === "password" ? 1 : .42)
            spacing: 30 * u
            Text {
                width: parent.width
                text: root.pages[page]?.title ?? ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignLeft
                color: "#f3f4f8"
                font { pixelSize: 64 * u; weight: Font.DemiBold }
            }
            Text {
                width: parent.width
                visible: text !== ""
                text: root.pages[page]?.help ?? ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignLeft
                lineHeight: 1.2
                color: "#aab2c3"
                font.pixelSize: 34 * u
            }
            Text {
                width: parent.width
                visible: problem !== ""
                text: problem
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignLeft
                color: "#ff9d9d"
                font.pixelSize: 34 * u
            }
            // At the top, because the keyboard on the screen covers the lower half. What is typed can be
            // read: with a remote it is slow, and one wrong letter means all over again.
            Rectangle {
                visible: page === "password"
                width: 1100 * u
                height: 96 * u
                radius: 18 * u
                color: "#1a1f2b"
                border { color: "#f0a070"; width: 4 * u }
                TextInput {
                    id: field
                    anchors { fill: parent; leftMargin: 32 * u; rightMargin: 32 * u }
                    verticalAlignment: TextInput.AlignVCenter
                    clip: true
                    color: "#f3f4f8"
                    font { family: "monospace"; pixelSize: 42 * u }
                    maximumLength: 64
                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                    onAccepted: text.length >= 5 ? join(text) : problem = say("failed")
                    Keys.onEscapePressed: back()
                    Keys.onBackPressed: back()
                }
            }
        }

        Choices {
            id: list
            u: root.u
            waits: saving
            visible: page !== "password"
            anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
            width: parent.width * .52
        }
    }
}
