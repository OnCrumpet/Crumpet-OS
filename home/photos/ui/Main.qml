// Three pages, one over the other: the albums, one album, one photo. Back leads to the one before,
// and from the first out of the app.
import QtQuick
import "../ui"

Window {
    id: window
    title: qsTr("Photos")
    visible: true
    visibility: Window.FullScreen
    color: Look.ground
    width: 1920
    height: 1080
    Binding { target: Look; property: "lines"; value: Math.min(window.height, window.width * 9 / 16) }

    onActiveChanged: if (active) phone.look()
    onClosing: Qt.quit()                // not when it is only hidden behind a video
    property string page: "start"
    property string asked: ""
    function show(name) {
        page = name
        ;({ start: start, album: album, photo: photo })[name].forceActiveFocus()
    }

    StartPage {
        id: start
        anchors.fill: parent
        focus: true
        visible: window.page === "start"
        onOpened: id => { album.toStart(); library.open(id); window.show("album") }
        onLeave: Qt.quit()
        onSend: phone.open(window)
    }
    AlbumPage {
        id: album
        anchors.fill: parent
        visible: window.page === "album"
        onLeave: { library.close(); window.asked = ""; window.show("start") }
        onOpened: (index, playing) => { photo.show(index, playing); window.show("photo") }
        onAsk: what => { sheet.from = album; sheet.ask(what) }
    }
    PhotoPage {
        id: photo
        anchors.fill: parent
        visible: window.page === "photo"
        onLeave: index => { album.goTo(index); window.show("album") }
        onAsk: what => { sheet.from = photo; sheet.ask(what) }
        onTell: text => note.say(text)
    }
    Sheet { id: sheet; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }

    // One line that goes away by itself.
    Rectangle {
        id: note
        function say(text) { words.text = text; opacity = 1; gone.restart() }
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 70 * Look.u }
        width: Math.min(words.implicitWidth, window.width * 0.7) + 72 * Look.u
        height: 84 * Look.u
        radius: height / 2
        color: Look.surface
        border { width: 1; color: Look.line }
        opacity: 0
        Behavior on opacity { NumberAnimation { duration: Look.smooth } }
        Words { id: words; anchors.centerIn: parent; width: Math.min(implicitWidth, window.width * 0.7); font.pixelSize: 28 * Look.u; Accessible.role: Accessible.AlertMessage; Accessible.name: text }
        Timer { id: gone; interval: 6000; onTriggered: note.opacity = 0 }
    }

    Connections {
        target: library
        function onLost(name) {
            photo.stop()
            if (sheet.visible) sheet.hide()
            window.show("start")
            note.say(qsTr("%1 was taken out").arg(name))
        }
        function onCannotOpen(name) { note.say(qsTr("%1 cannot be read").arg(name)) }
        // Another app wants to have this folder shown, and then this file of it.
        function onOpened() { if (library.album.startsWith("asked:") && library.album !== window.asked) { window.asked = library.album; photo.stop(); if (sheet.visible) sheet.hide(); album.toStart(); window.show("album") } }
        function onAsked(index) { album.goTo(index); photo.show(index, false); window.show("photo") }
    }
    Connections {
        target: phone
        function onCannotOpen(name) { note.say(qsTr("%1 could not be opened").arg(name)) }
    }
    Component.onCompleted: if (library.album) { asked = library.album; show("album") }
}
