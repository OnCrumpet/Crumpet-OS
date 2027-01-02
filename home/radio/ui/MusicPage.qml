// All albums from this device, from what is plugged in and from shared folders.
import QtQuick
import "../ui"

Shelf {
    id: page
    signal ask(var what)
    signal askSearch
    signal playing
    signal opened(string id)
    signal openPlaylists
    signal putInList(var ids)
    signal openRadio(string kind)
    Kinds { id: names }
    title: qsTr("Your music")
    album: true
    holds: true
    shape: 1
    least: 270 * Look.u
    readonly property var trouble: library.places.find(place => place.on && place.trouble !== "")
    readonly property string says: trouble ? trouble.name + ": " + (trouble.password ? qsTr("It needs a password. Open it in Files, and let Files remember the password.") : trouble.trouble) : ""
    line: !library.any ? "" : library.looking ? qsTr("Looking for more…") : says || qsTr("Albums: %1").arg(Number(library.count).toLocaleString(Qt.locale(), "f", 0))
    count: library.count
    item: index => Object.assign({ kind: "album" }, library.at(index))
    indexOf: id => library.indexOf(id)
    about: item => [item.by, item.year].filter(one => one).join(" · ")
    marks: item => ({ on: radio.now.state !== "" && !radio.now.station && !!radio.now.album && radio.now.album === item.name && radio.now.cover === item.cover })
    back: () => { if (!library.search) return false; library.search = ""; return true }
    emptyTitle: library.any ? qsTr("Nothing here fits") : library.looking || !looked ? qsTr("Looking for music…") : qsTr("No music here yet")
    emptyText: library.any ? qsTr("Back shows all of them again.") : library.looking || !looked ? "" : says || qsTr("Your own music shows up here with its covers: from Music and Downloads on this device, from a USB stick, and from shared folders at home that were opened in Files.") + "\n\n" + qsTr("Until then, the buttons above play music from the radio.")
    /// Whether the first search has ended. Until then there are no buttons, as it is not clear yet which.
    property bool looked: false
    // Not at once: a place can be added a moment after the others.
    Timer { interval: 500; running: page.visible && !page.looked && !library.looking; onTriggered: page.looked = true }
    // A shared folder can take minutes to say nothing.
    Timer { interval: 10000; running: page.visible && !page.looked; onTriggered: page.looked = true }
    /// What holds the music may be what was switched off. One that hangs is switched off there, too.
    readonly property bool choice: library.places.length > 1 || library.places.some(place => !place.on)
    readonly property var orders: [{ id: "name", text: qsTr("By name") }, { id: "by", text: qsTr("By artist") }, { id: "added", text: qsTr("Newest here first") }]

    knobs: [
        ...(radio.now.state ? [{ id: "playing", sign: "sound", text: qsTr("Playing now"), run: () => page.playing() }] : []),
        // All of these at once: one that came later would take the place of another under one's thumb.
        ...(!library.any && !page.looked ? [] : !library.any ? [
            // Whoever has none came to hear music all the same.
            ...["jazz", "classical", "oldies"].map(kind => ({ id: kind, sign: "globe", text: names.names[kind], run: () => page.openRadio(kind) })),
            // The places also lead to Files and to looking again.
            ...(page.choice ? [{ id: "places", sign: "folder", text: qsTr("Places"), run: () => page.askPlaces() }] : [
                ...(neighbour.files ? [{ id: "files", sign: "computer", text: qsTr("Open Files"), run: () => neighbour.openFiles() }] : []),
                { id: "again", sign: "restart", text: qsTr("Look again"), run: () => library.again() }])
        ] : [
            { id: "mixed", sign: "mixed", text: qsTr("Play all mixed"), run: () => { radio.playAlbum("", 0, true); page.playing() } },
            { id: "playlists", sign: "list", text: qsTr("Playlists"), run: () => page.openPlaylists() },
            { id: "search", sign: "zoom", text: library.search ? "“" + library.search + "”" : qsTr("Search"), run: () => page.askSearch() },
            { id: "order", sign: "down", text: page.orders.find(one => one.id === library.order)?.text || page.orders[0].text, run: () => page.askOrder() },
            { id: "places", sign: "folder", text: qsTr("Places"), run: () => page.askPlaces() }
        ])
    ]
    function askOrder() { ask({ title: qsTr("Order"), choices: orders.map(one => ({ label: one.text, kind: "choice", value: library.order === one.id, run: () => library.order = one.id })) }) }
    function askPlaces() {
        ask({ title: qsTr("Places"), text: qsTr("Music is looked for in these."), choices: [
            ...library.places.map(place => ({ label: place.name, sign: place.sign, kind: "switch", value: place.on, run: () => library.setPlace(place.id, !place.on),
                about: !place.on ? "" : place.password ? qsTr("It needs a password. Open it in Files, and let Files remember the password.") : place.trouble || (place.looking ? qsTr("Looking…") : qsTr("Songs: %1").arg(Number(place.count).toLocaleString(Qt.locale(), "f", 0))) })),
            ...(neighbour.files ? [{ label: qsTr("Find a shared folder"), about: qsTr("Files opens. A folder that was opened there shows up here."), sign: "computer", kind: "go", run: () => neighbour.openFiles() }] : []),
            { label: qsTr("Look again"), sign: "restart", run: () => library.again() }] })
    }
    onChosen: item => opened(item.id)
    onHeld: item => putInList(playlists.songsOfAlbum(item.id))
    Connections { target: library; function onChanged() { page.settle() } }
    Connections { target: radio; function onNowChanged() { page.version++ } }
}
