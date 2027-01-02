// The first page, the stations, the albums, the playlists, one of either, the podcasts, one of them, and what plays. Back leads to where one came from, and
// from the first page out of the app. Music goes on then.
import QtQuick
import "../ui"

Window {
    id: window
    title: qsTr("Listen")
    visible: true
    visibility: Window.FullScreen
    color: Look.ground
    width: 1920
    height: 1080
    Binding { target: Look; property: "lines"; value: Math.min(window.height, window.width * 9 / 16) }

    // The home screen closes an app with its music.
    onClosing: Qt.quit()
    // Also when somebody left with the Home button.
    onActiveChanged: { radio.hidden = !active; if (active) { playing.wake(); who.look() } }

    property var path: ["start"]
    readonly property string page: path[path.length - 1]
    readonly property var pages: ({ start: start, radio: stations, music: albums, album: album, playlists: mixes, playlist: mix, podcasts: casts, show: show_, playing: playing })
    readonly property Item current: pages[page]
    /// One that is open already is where Back leads to, too.
    function show(name) { const at = path.indexOf(name); path = at < 0 ? [...path, name] : path.slice(0, at + 1); current.forceActiveFocus() }
    function back() { sheet.hide(); if (path.length > 1) path = path.slice(0, -1); current.forceActiveFocus() }
    function showPlaying() { playing.enter(); show("playing") }
    function showRadio(kind) {
        // What was looked for last is still there, unless it was something else.
        if (radio.kind !== kind || radio.search || !radio.list.length || radio.silent) radio.kind = kind
        stations.enter()
        show("radio")
    }
    function showPodcasts() { podcasts.look(); casts.enter(); show("podcasts") }
    function openShow(feed) { podcasts.open(feed); show_.enter(); show("show") }
    /// Asks which one these songs are to go into.
    function putInList(ids, from) {
        if (!ids.length) return
        sheet.from = from
        sheet.ask({ title: qsTr("Add to a playlist"), choices: [
            { label: qsTr("New playlist"), sign: "plus", run: () => nameList(qsTr("What is the playlist called?"), from, typed => { const name = playlists.make(typed, ids); if (name) note.say(qsTr("It is in %1 now").arg(name)) }) },
            ...playlists.all.map(one => ({ label: one.name, sign: "list", about: qsTr("Songs: %1").arg(Number(one.count).toLocaleString(Qt.locale(), "f", 0)), run: () => {
                const added = playlists.add(one.name, ids)
                if (added >= 0) note.say((added ? qsTr("It is in %1 now") : qsTr("It is in %1 already")).arg(one.name))
            } }))] })
    }
    function nameList(title, from, then, text = "") {
        keyboard.from = from
        keyboard.ask({ title: title, text: text, capital: true, finish: qsTr("Done"), least: 1, done: typed => { if (typed.trim()) then(typed.trim()) } })
    }
    function leave() {
        if (!["playing", "opening"].includes(radio.now.state)) { Qt.quit(); return }
        // The window stays known to the home screen, which shows that the app is open and can close it.
        window.showMinimized()
    }

    Item {
        anchors.fill: parent
        // Works on every page.
        Keys.onPressed: event => {
            const does = { [Qt.Key_MediaTogglePlayPause]: radio.toggle, [Qt.Key_MediaPlay]: radio.toggle, [Qt.Key_MediaPause]: radio.toggle, [Qt.Key_MediaNext]: radio.next, [Qt.Key_MediaPrevious]: radio.previous }[event.key]
            if (does && !event.isAutoRepeat) does()
            event.accepted = !!does
        }
        StartPage {
            id: start
            anchors.fill: parent
            focus: true
            visible: window.page === "start"
            onLeave: window.leave()
            onOpenRadio: kind => window.showRadio(kind)
            onOpenMusic: { library.open(); albums.enter(); window.show("music") }
            onOpenPodcasts: window.showPodcasts()
            onOpenShow: feed => window.openShow(feed)
            onPlaying: window.showPlaying()
        }
        RadioPage {
            id: stations
            anchors.fill: parent
            visible: window.page === "radio"
            onLeave: window.back()
            onPlaying: window.showPlaying()
            onAsk: what => { sheet.from = stations; sheet.ask(what) }
            onAskSearch: {
                keyboard.from = stations
                keyboard.ask({ title: qsTr("Search for a station"), own: true, finish: qsTr("Search"), done: typed => radio.search = typed.trim() })
            }
        }
        MusicPage {
            id: albums
            anchors.fill: parent
            visible: window.page === "music"
            onLeave: window.back()
            onPlaying: window.showPlaying()
            onOpened: id => { album.enter(id); window.show("album") }
            onOpenPlaylists: { playlists.look(); mixes.enter(); window.show("playlists") }
            onPutInList: ids => window.putInList(ids, albums)
            onOpenRadio: kind => window.showRadio(kind)
            onAsk: what => { sheet.from = albums; sheet.ask(what) }
            onAskSearch: {
                keyboard.from = albums
                keyboard.ask({ title: qsTr("Search for music"), own: true, finish: qsTr("Search"), done: typed => library.search = typed.trim() })
            }
        }
        AlbumPage {
            id: album
            anchors.fill: parent
            visible: window.page === "album"
            onLeave: window.back()
            onPlaying: window.showPlaying()
            onPutInList: ids => window.putInList(ids, album)
        }
        PlaylistsPage {
            id: mixes
            anchors.fill: parent
            visible: window.page === "playlists"
            onLeave: window.back()
            onPlaying: window.showPlaying()
            onOpened: name => { mix.enter(name, true); window.show("playlist") }
            onWantsNew: window.nameList(qsTr("What is the playlist called?"), mixes, typed => { const name = playlists.make(typed); if (name) mixes.opened(name) })
        }
        AlbumPage {
            id: mix
            anchors.fill: parent
            visible: window.page === "playlist"
            onLeave: window.back()
            onPlaying: window.showPlaying()
            onOpenMusic: window.show("music")
            onPutInList: ids => window.putInList(ids, mix)
            onTold: text => note.say(text)
            onAsk: what => { sheet.from = mix; sheet.ask(what) }
            onWantsName: window.nameList(qsTr("What is the playlist called?"), mix, typed => playlists.rename(mix.album, typed), mix.album)
        }
        PodcastsPage {
            id: casts
            anchors.fill: parent
            visible: window.page === "podcasts"
            onLeave: window.back()
            onPlaying: window.showPlaying()
            onOpened: feed => window.openShow(feed)
            onAsk: what => { sheet.from = casts; sheet.ask(what) }
            onAskSearch: {
                keyboard.from = casts
                keyboard.ask({ title: qsTr("Search for a podcast"), own: true, finish: qsTr("Search"), done: typed => podcasts.search = typed.trim() })
            }
        }
        ShowPage {
            id: show_
            anchors.fill: parent
            visible: window.page === "show"
            onLeave: window.back()
            onPlaying: window.showPlaying()
        }
        PlayingPage {
            id: playing
            anchors.fill: parent
            visible: window.page === "playing"
            onLeave: window.back()
            onOpenShow: feed => window.openShow(feed)
            onPutInList: ids => window.putInList(ids, playing)
        }
    }
    Sheet { id: sheet; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }
    Keyboard { id: keyboard; knows: place; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }
    Reader { id: reader; window: window.active ? window : null }

    // One line that goes away by itself.
    Rectangle {
        id: note
        function say(text) { words.text = text; opacity = 1; gone.restart(); reader.tell([text]) }
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 60 * Look.u }
        width: Math.min(words.implicitWidth, window.width * 0.7) + 72 * Look.u
        height: 84 * Look.u
        radius: height / 2
        color: Look.surface
        border { width: 1; color: Look.line }
        opacity: 0
        Behavior on opacity { NumberAnimation { duration: Look.smooth } }
        Words { id: words; anchors.centerIn: parent; width: Math.min(implicitWidth, window.width * 0.7); font.pixelSize: 28 * Look.u; Accessible.role: Accessible.AlertMessage; Accessible.name: text }
        Timer { id: gone; interval: 7000; onTriggered: note.opacity = 0 }
    }
    Connections { target: library; function onTold(text) { note.say(text) } }
    Connections { target: podcasts; function onNotFetched() { note.say(qsTr("There is no answer from the internet")) } }
    Connections {
        target: radio
        function onTold(text) { playing.wake(); note.say(text) }
        function onNowChanged() {
            if (radio.now.state !== "" || !window.path.includes("playing")) return
            // Nor is Back to lead there any more.
            if (window.page === "playing") window.back(); else window.path = window.path.filter(one => one !== "playing")
        }
        function onWanted(kind) {
            window.showFullScreen(); window.raise(); window.requestActivate()
            if (!kind) return
            sheet.hide(); keyboard.hide()
            window.path = ["start"]
            if (kind === "podcasts") window.showPodcasts(); else window.showRadio(kind)
        }
    }
}
