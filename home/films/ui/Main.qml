// All covers, and over them one film. Back leads to where one came from, and from the first page out
// of the app.
import QtQuick
import "../ui"

Window {
    id: window
    title: qsTr("Films")
    visible: true
    visibility: Window.FullScreen
    color: Look.ground
    width: 1920
    height: 1080
    Binding { target: Look; property: "lines"; value: Math.min(window.height, window.width * 9 / 16) }

    onClosing: Qt.quit()                // not when it is only hidden behind a film
    property string page: "start"
    readonly property Item current: page === "film" ? film_ : start
    function show(name) { page = name; current.forceActiveFocus() }

    StartPage {
        id: start
        anchors.fill: parent
        focus: true
        visible: window.page === "start"
        onOpened: id => { film_.enter(id); window.show("film") }
        onLeave: Qt.quit()
        onAsk: what => { sheet.from = start; sheet.ask(what) }
        onAskSearch: {
            keyboard.from = start
            keyboard.ask({ title: qsTr("Search for a film"), own: true, finish: qsTr("Search"), done: typed => library.search = typed.trim() })
        }
    }
    TitlePage {
        id: film_
        anchors.fill: parent
        visible: window.page === "film"
        onLeave: {
            library.giveUp()
            note.opacity = 0
            sheet.hide()                // What it asks about can be gone.
            window.show("start")
        }
        onAsk: what => { sheet.from = film_; sheet.ask(what) }
    }
    Sheet { id: sheet; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }
    Keyboard { id: keyboard; knows: place; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }

    // Not while a film plays: its own sound is what counts then.
    Reader { id: reader; window: window.active ? window : null }

    // One line that goes away by itself.
    Rectangle {
        id: note
        function say(text, long) { words.text = text; opacity = 1; gone.interval = long ? 60000 : 7000; gone.restart(); reader.tell([text]) }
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
    Connections {
        target: library
        function onTold(text) { note.say(text, false) }
        function onOpening(title) { note.say(qsTr("Opening “%1”…").arg(title), true) }
        function onBack(id, piece) { if (window.page === "film" && film_.film === id) film_.after(piece) }
    }
    Connections { target: film; function onEnded(how) { if (how !== "failed") note.opacity = 0 } }
}
