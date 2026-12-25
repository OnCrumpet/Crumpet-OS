// Choosing a town. The list is on the device, so nothing that is typed here is sent anywhere.
import QtQuick
import "../ui"

FocusScope {
    id: page
    signal type(var what)
    signal done(int at)
    visible: false
    property string stage: "near"      // or "found", "countries", "country"
    property string typed
    property string land               // the country's name
    property var towns: []
    property var lands: []
    function open() { stage = "near"; towns = weather.largest(""); show() }
    function show() { visible = true; lines.toFirst(); lines.forceActiveFocus() }
    function ask() { type({ title: qsTr("Which town?"), capital: true, least: 1, finish: qsTr("Search"), done: text => { typed = text; towns = weather.find(text); stage = "found"; show() } }) }
    function take(town) { visible = false; done(weather.add(town.spot)) }
    function toCountries() {
        if (!lands.length) {
            const have = weather.countries(), seen = {}
            lands = [...place.countries(false), ...place.countries(true)].filter(one => have.includes(one.id) && !seen[one.id] && (seen[one.id] = true))
        }
        stage = "countries"
        show()
    }
    function back() {
        if (stage === "near") { visible = false; done(-1) }
        else if (stage === "country") toCountries()
        else open()
    }
    readonly property string heading: stage === "near" ? qsTr("Choose a place") : stage === "found" ? (towns.length ? qsTr("Towns called “%1”").arg(typed) : qsTr("No town called “%1” was found").arg(typed)) : stage === "countries" ? qsTr("Which country?") : land
    Words { id: title; anchors { left: lines.left; top: parent.top; topMargin: 70 * Look.u } width: lines.width; text: page.heading; wrapMode: Text.Wrap; maximumLineCount: 2; font { pixelSize: 54 * Look.u; weight: Font.Bold } }
    Lines {
        id: lines
        readonly property var spokenTitle: title.text
        anchors { horizontalCenter: parent.horizontalCenter; top: title.bottom; topMargin: 36 * Look.u; bottom: parent.bottom; bottomMargin: 40 * Look.u }
        width: Math.min(1200 * Look.u, parent.width - 2 * Look.side)
        readonly property var chosen: page.towns.map(town => ({ label: town.name, about: town.about, run: () => page.take(town) }))
        readonly property var search: ({ label: page.stage === "found" ? qsTr("Type another name") : qsTr("Type its name"), sign: "keyboard", run: () => page.ask() })
        list: page.stage === "countries" ? page.lands.map(one => ({ label: one.name, kind: "go", run: () => { page.land = one.name; page.towns = weather.largest(one.id); page.stage = "country"; page.show() } }))
            : page.stage === "found" ? [...chosen, search, ...(chosen.length ? [] : [{ kind: "says", label: "", about: qsTr("Very small places are not in the list. The nearest town has almost the same weather.") }])]
            : page.stage === "country" ? [...chosen, search]
            : [search, { label: qsTr("Another country"), sign: "globe", kind: "go", run: () => page.toCountries() }, { kind: "head", label: qsTr("Large towns in your country") }, ...chosen]
        onBack: page.back()
    }
}
