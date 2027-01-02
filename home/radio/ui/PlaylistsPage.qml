// The playlists that somebody made here, or that another program put into Music/Playlists.
import QtQuick
import "../ui"

Shelf {
    id: page
    signal playing
    signal opened(string name)
    signal wantsNew
    title: qsTr("Playlists")
    album: true
    shape: 1
    least: 270 * Look.u
    readonly property var lists: playlists.all
    count: lists.length
    item: index => lists[index] || {}
    indexOf: id => lists.findIndex(one => one.id === id)
    about: item => item.name ? qsTr("Songs: %1").arg(Number(item.count).toLocaleString(Qt.locale(), "f", 0)) : ""
    emptySign: "list"
    emptyTitle: qsTr("No playlists yet")
    emptyText: qsTr("Hold OK on an album or a song, and it can go into one.")
    knobs: [
        ...(radio.now.state ? [{ id: "playing", sign: "sound", text: qsTr("Playing now"), run: () => page.playing() }] : []),
        { id: "new", sign: "plus", text: qsTr("New playlist"), run: () => page.wantsNew() }
    ]
    onChosen: item => opened(item.id)
    onListsChanged: settle()
}
