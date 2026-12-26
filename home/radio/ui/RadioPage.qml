// The stations of a country, those that people there know first.
import QtQuick
import "../ui"

Shelf {
    id: page
    signal ask(var what)
    signal askSearch
    signal playing
    Kinds { id: names }
    title: qsTr("Radio")
    /// First those where the language of this TV is spoken, and then the others: the second list leaves them out.
    function countries() { return [...place.countries(false), ...place.countries(true)] }
    // By itself, as making that list takes a while and "radio" tells of every change of the stations.
    readonly property string country: radio.country
    readonly property string land: country ? countries().find(one => one.id === country)?.name || country : qsTr("The whole world")
    line: radio.looking ? "" : radio.search ? qsTr("Stations called “%1”, from everywhere").arg(radio.search)
        : radio.silent && count ? qsTr("There is no answer from the internet. These are the stations from last time.") : count ? qsTr("Hold OK on a station to keep it on the first page.") : ""
    count: radio.list.length
    item: index => radio.list[index] || {}
    indexOf: id => radio.list.findIndex(one => one.id === id)
    about: item => names.about(item)
    marks: item => ({ own: radio.isOwn(item.id), on: radio.now.state !== "" && radio.now.id === item.id })
    back: () => { if (!radio.search) return false; radio.search = ""; return true }
    holds: true
    emptySign: radio.silent ? "offline" : "globe"
    emptyTitle: radio.looking ? qsTr("Looking for stations…") : radio.silent ? qsTr("There is no answer from the internet") : qsTr("No station found")
    emptyText: radio.looking ? "" : radio.silent ? qsTr("Radio comes over the internet. Is this device connected?") : radio.search ? qsTr("Back shows all of them again.") : ""

    knobs: [
        ...(radio.silent ? [{ id: "again", sign: "restart", text: qsTr("Try again"), run: () => radio.look(true) }] : []),
        ...(radio.now.state ? [{ id: "playing", sign: "sound", text: qsTr("Playing now"), run: () => page.playing() }] : []),
        { id: "search", sign: "zoom", text: radio.search ? "“" + radio.search + "”" : qsTr("Search"), run: () => page.askSearch() },
        { id: "country", sign: "globe", text: page.land, run: () => page.askCountry() },
        { id: "kind", sign: "music", text: radio.kind ? names.names[radio.kind] : qsTr("Everything"), run: () => page.askKind() },
        { id: "more", sign: "settings", text: qsTr("More"), run: () => page.askMore() }
    ]
    function askKind() {
        ask({ title: qsTr("What do you want to hear?"), choices: ["", ...radio.kinds].map(kind => ({ label: kind ? names.names[kind] : qsTr("Everything"), kind: "choice", value: radio.kind === kind && !radio.search, run: () => radio.kind = kind })) })
    }
    function askCountry() {
        const all = countries()
        const home = all.filter(one => one.id === place.country), rest = all.filter(one => one.id !== place.country)
        ask({ title: qsTr("From which country?"), choices: [...home, { id: "", name: qsTr("The whole world") }, ...rest].map(one => ({ label: one.name, kind: "choice", value: radio.country === one.id && !radio.search, run: () => radio.country = one.id })) })
    }
    function askMore() {
        ask({ title: qsTr("Radio"), text: qsTr("The list of stations comes from Radio Browser, where everybody can add one. It learns which country and what you look for, and each station that you play sees your internet address, as websites do."), choices: [
            { label: qsTr("Help Radio Browser"), about: qsTr("Tells it which stations you play, without your name. It counts them, to put the ones people like first."), sign: "people", kind: "switch", value: radio.counts, run: () => radio.counts = !radio.counts },
            ...(radio.lately.length ? [{ label: qsTr("Forget what was played lately"), sign: "bin", run: () => radio.forgetLately() }] : []),
            { label: qsTr("Fetch the stations again"), sign: "restart", run: () => radio.look(true) }] })
    }
    onChosen: item => { radio.playStation(item.id, "list"); playing() }
    onHeld: item => radio.keep(item.id, !radio.isOwn(item.id))
    Connections { target: radio; function onListChanged() { page.settle() } function onKeptChanged() { page.version++ } function onNowChanged() { page.version++ } }
}
