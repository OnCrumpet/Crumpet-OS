// The podcasts there are, the best known in the language of the device first.
import QtQuick
import "../ui"

Shelf {
    id: page
    signal ask(var what)
    signal askSearch
    signal playing
    signal opened(string feed)
    Kinds { id: names }
    title: qsTr("Podcasts")
    album: true
    shape: 1
    least: 270 * Look.u
    line: podcasts.looking ? "" : podcasts.search ? qsTr("Podcasts for “%1”, in every language").arg(podcasts.search) : count ? qsTr("Hold OK on a podcast to keep it on the first page.") : ""
    count: podcasts.count
    item: index => { const one = podcasts.at(index); return one.id ? one : ({}) }
    indexOf: feed => podcasts.indexOf(feed)
    about: item => [item.grown ? qsTr("For grown-ups") : "", item.by].filter(one => one).join(" · ")
    marks: item => ({ own: !!item.id && podcasts.isOwn(item.id), on: radio.now.state !== "" && !!item.id && radio.now.feed === item.id })
    back: () => { if (!podcasts.search) return false; podcasts.search = ""; return true }
    holds: true
    ownWords: qsTr("One of your podcasts")
    emptySign: podcasts.silent ? "offline" : "microphone"
    emptyTitle: podcasts.looking ? qsTr("Looking for podcasts…") : podcasts.silent ? qsTr("There is no answer from the internet") : qsTr("No podcast found")
    emptyText: podcasts.looking ? "" : podcasts.silent ? qsTr("Podcasts come over the internet. Is this device connected?") : podcasts.search ? qsTr("Back shows all of them again.") : ""

    /// Of these Qt gives the name of one country's kind, such as "American English".
    readonly property var plainly: ({ en: "English", es: "Español", pt: "Português", zh: "中文" })
    function tongue(code) { if (!code) return qsTr("Every language"); const name = plainly[code] || Qt.locale(code).nativeLanguageName; return name ? name.charAt(0).toLocaleUpperCase(Qt.locale(code).name) + name.slice(1) : code }
    knobs: [
        ...(podcasts.silent ? [{ id: "again", sign: "restart", text: qsTr("Try again"), run: () => podcasts.look(true) }] : []),
        ...(radio.now.state ? [{ id: "playing", sign: "sound", text: qsTr("Playing now"), run: () => page.playing() }] : []),
        { id: "search", sign: "zoom", text: podcasts.search ? "“" + podcasts.search + "”" : qsTr("Search"), run: () => page.askSearch() },
        { id: "kind", sign: "list", text: podcasts.kind ? names.shows[podcasts.kind] : qsTr("Everything"), run: () => page.askKind() },
        { id: "language", sign: "globe", text: page.tongue(podcasts.language), run: () => page.askLanguage() },
        { id: "more", sign: "settings", text: qsTr("More"), run: () => page.askMore() }
    ]
    function askKind() {
        ask({ title: qsTr("What do you want to hear?"), choices: ["", ...podcasts.kinds].map(kind => ({ label: kind ? names.shows[kind] : qsTr("Everything"), kind: "choice", value: podcasts.kind === kind && !podcasts.search, run: () => podcasts.kind = kind })) })
    }
    function askLanguage() {
        const own = podcasts.languages.filter(one => one === place.language), rest = podcasts.languages.filter(one => one !== place.language)
        ask({ title: qsTr("In which language?"), choices: [...own, "", ...rest].map(one => ({ label: page.tongue(one), kind: "choice", value: podcasts.language === one && !podcasts.search, run: () => podcasts.language = one })) })
    }
    function askMore() {
        ask({ title: qsTr("Podcasts"), text: qsTr("The list is made from Podcast Index and comes from GitHub, all of it at once, so nobody learns what you look for. The pictures, the episodes and the sound come from the makers of each podcast, who see your internet address, as websites do."), choices: [
            ...(radio.lately.length ? [{ label: qsTr("Forget what was played lately"), sign: "bin", run: () => radio.forgetLately() }] : []),
            { label: qsTr("Fetch the list again"), sign: "restart", run: () => podcasts.look(true) }] })
    }
    onChosen: item => opened(item.id)
    onHeld: item => podcasts.keep(item.id, !podcasts.isOwn(item.id))
    Connections { target: podcasts; function onListChanged() { page.settle() } }
    Connections { target: radio; function onKeptChanged() { page.version++ } function onNowChanged() { page.version++ } }
}
