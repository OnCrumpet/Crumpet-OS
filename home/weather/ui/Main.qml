// Four pages side by side: the weather, timers, alarms and settings, with their names on top. Up
// leads to the names, Back from a page too, and from there out of the app.
import QtQuick
import "../ui"

Window {
    id: window
    title: qsTr("Weather and clock")
    visible: true
    visibility: Window.FullScreen
    color: Look.ground
    width: 1920
    height: 1080
    Binding { target: Look; property: "lines"; value: Math.min(window.height, window.width * 9 / 16) }
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true

    property string page: startsRinging ? "timers" : "weather"
    property bool unsaved: false
    readonly property var pages: ({ weather: sky, timers: timers, alarms: alarms, settings: settings })
    readonly property bool choosing: towns.visible || time.visible || days.visible || day.visible

    // The light behind the page is that of the sky.
    readonly property string sign: page === "weather" && sky.here && sky.here.known ? sky.here.now.sign : ""
    readonly property color light: sign === "weather-sun" ? "#2f6ea8" : sign === "weather-sun-cloud" ? "#37658f" : sign === "weather-night" ? "#232a5c" : sign === "weather-night-cloud" ? "#2a3050"
        : sign === "weather-thunder" ? "#4a3a66" : sign === "weather-snow" || sign === "weather-sleet" ? "#4a6478" : sign ? "#384b5c" : "#2a3346"
    Image { anchors.fill: parent; visible: !Look.contrast; sourceSize.width: 640; source: "image://glow/" + window.light.toString().slice(-6) }

    function show(name) { page = name }
    /// From crumpet-clock, while the app is open already.
    function ring() { ringing.wanted = true; late.restart() }
    function say(what) { note.text = what; note.opacity = 1; gone.restart() }
    Component.onCompleted: { if (page === "weather" && !weather.places.length) sky.enter(); else tabs.forceActiveFocus() }

    Item {
        anchors.fill: parent
        visible: !window.choosing
        FocusScope {
            id: tabs
            focus: true
            x: 0
            y: 48 * Look.u
            width: parent.width
            height: 72 * Look.u
            readonly property var list: [
                { page: "weather", sign: "weather-sun-cloud", label: qsTr("Weather") },
                { page: "timers", sign: "timer", label: qsTr("Timers") },
                { page: "alarms", sign: "bell", label: qsTr("Alarms") },
                { page: "settings", sign: "settings", label: qsTr("Settings") }
            ]
            readonly property int at: list.findIndex(one => one.page === window.page)
            readonly property var spoken: [list[at].label]
            Press { id: press }
            Keys.onPressed: event => {
                const by = event.key === Qt.Key_Left ? -1 : event.key === Qt.Key_Right ? 1 : 0
                if (by) {
                    event.accepted = true
                    const next = at + (place.rightToLeft ? -by : by)
                    if (next >= 0 && next < list.length) window.show(list[next].page)
                } else if (event.key === Qt.Key_Down || press.isOk(event.key)) {
                    event.accepted = true
                    if (!event.isAutoRepeat) window.pages[window.page].enter()
                } else if (press.isBack(event.key) && !event.isAutoRepeat) {
                    event.accepted = true
                    Qt.quit()
                }
            }
            Row {
                anchors { left: parent.left; leftMargin: Look.side }
                spacing: 14 * Look.u
                Repeater {
                    model: tabs.list
                    Pill {
                        required property var modelData
                        required property int index
                        sign: modelData.sign
                        text: modelData.label
                        chosen: tabs.activeFocus && index === tabs.at
                        used: index === tabs.at
                        onPressed: { window.show(modelData.page); tabs.forceActiveFocus() }
                    }
                }
            }
            Words {
                id: clock
                anchors { right: parent.right; rightMargin: Look.side; verticalCenter: parent.verticalCenter }
                // With large letters the names need the room.
                visible: window.width > 1500 * Look.u
                function tick() { const now = new Date(); text = bells.written(now.getHours() * 60 + now.getMinutes()) }
                Component.onCompleted: tick()
                font { pixelSize: 44 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } }
                Timer { interval: 1000; running: true; repeat: true; onTriggered: clock.tick() }
            }
        }
        Item {
            anchors { fill: parent; topMargin: 150 * Look.u }
            SkyPage {
                id: sky
                anchors.fill: parent
                visible: window.page === "weather"
                onLeave: tabs.forceActiveFocus()
                onChoose: towns.open()
                onOpen: date => day.open(sky.at, date)
                onAsk: what => { sheet.from = sky; sheet.ask(what) }
            }
            TimersPage {
                id: timers
                anchors.fill: parent
                visible: window.page === "timers"
                onLeave: tabs.forceActiveFocus()
                onOther: time.ask({ title: qsTr("How long?"), lasts: true, minutes: 25, done: minutes => { bells.time(minutes * 60); timers.enter() }, no: () => timers.enter() })
                onAsk: what => { sheet.from = timers; sheet.ask(what) }
            }
            AlarmsPage {
                id: alarms
                anchors.fill: parent
                visible: window.page === "alarms"
                onLeave: tabs.forceActiveFocus()
                onTime: what => time.ask(what)
                onDays: what => days.ask(what)
                onAsk: what => { sheet.from = alarms; sheet.ask(what) }
            }
            ChoicesPage {
                id: settings
                anchors.fill: parent
                visible: window.page === "settings"
                onLeave: tabs.forceActiveFocus()
            }
        }
    }
    TownsPage {
        id: towns
        anchors.fill: parent
        onType: what => { keyboard.from = towns; keyboard.ask(what) }
        onDone: at => { window.show("weather"); if (at >= 0) sky.at = at; sky.enter() }
    }
    TimePage { id: time; anchors.fill: parent }
    DaysPage { id: days; anchors.fill: parent }
    DayPage { id: day; anchors.fill: parent; onDone: date => { sky.toDay(date) } }
    Sheet { id: sheet }
    Keyboard { id: keyboard; knows: place }

    // The home screen shows what rings over every app. Where there is another home screen, this does.
    Rectangle {
        id: ringing
        property bool wanted: startsRinging
        property Item before: null
        readonly property bool open: wanted && bells.ringing.length > 0
        anchors.fill: parent
        visible: open
        color: "#cc05070b"
        // It may have been ended before this app heard of it: then the next is not for this one.
        Timer { id: late; interval: 5000; onTriggered: if (!ringing.open) ringing.wanted = startsRinging }
        function begin() {
            before = window.activeFocusItem
            // A card of a row is made anew at the full hour, the row stays.
            if (before && before.ListView.view) before = before.ListView.view
            card.start()
        }
        onOpenChanged: {
            if (open) return begin()
            Qt.callLater(() => { if (!open) wanted = startsRinging })
            if (before) before.forceActiveFocus()
        }
        RingCard { id: card; anchors.centerIn: parent; shows: ringing.open; onOver: if (startsRinging) Qt.quit() }
        Component.onCompleted: if (open) begin()
    }
    Connections {
        target: bells
        function onCouldNot() { window.say(qsTr("The timers and alarms do not answer. Try it again.")) }
        function onChanged() { if (bells.unsaved && !window.unsaved) window.say(qsTr("The storage is full, so this is lost when the device is switched off.")); window.unsaved = bells.unsaved }
    }
    Rectangle {
        id: note
        property alias text: said.text
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 70 * Look.u }
        width: Math.min(said.implicitWidth, window.width * 0.7) + 72 * Look.u
        height: 84 * Look.u
        radius: height / 2
        color: Look.surface
        border { width: 1; color: Look.line }
        opacity: 0
        Words { id: said; anchors.centerIn: parent; width: Math.min(implicitWidth, window.width * 0.7); font.pixelSize: 28 * Look.u }
        Timer { id: gone; interval: 6000; onTriggered: note.opacity = 0 }
        onOpacityChanged: if (opacity === 1) reader.tell([text])
    }
    Reader { id: reader; window: window.active ? window : null }
}
