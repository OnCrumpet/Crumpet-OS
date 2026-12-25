// The weather of one place: now, by the hour and by the day. The row on top changes the place.
import QtQuick
import "../ui"

FocusScope {
    id: page
    signal leave
    signal choose
    signal ask(var what)
    signal open(string date)
    property int at: 0
    property string part: "places"     // or "hours" or "days"
    readonly property var here: weather.places[Math.min(at, weather.places.length - 1)] || null
    readonly property var now: here && here.known ? here.now : null
    readonly property var parts: here && here.known ? ["places", ...(here.hours.length ? ["hours"] : []), "days"] : ["places"]
    function enter() { if (!here) { first.forceActiveFocus(); return } go("places") }
    /// Back from the page of a day.
    function toDay(date) {
        const which = here && here.known ? here.days.findIndex(one => one.date === date) : -1
        if (which < 0) return enter()
        go("days")
        days.choose(which)
    }
    function go(name) { part = name; ({ places: places, hours: hours, days: days })[name].forceActiveFocus() }
    onHereChanged: if (activeFocus && !parts.includes(part)) go("places")

    Press { id: press }
    // Up and down between the rows.
    function moved(event) {
        const by = event.key === Qt.Key_Up ? -1 : event.key === Qt.Key_Down ? 1 : 0
        if (by) {
            event.accepted = true
            const next = parts[parts.indexOf(part) + by]
            if (next) go(next)
            else if (by < 0) leave()
        } else if (press.isBack(event.key) && !event.isAutoRepeat) {
            event.accepted = true
            part === "places" ? leave() : go("places")
        }
    }

    // Before a place was chosen. What is sent, and to whom, is said before anything is.
    FocusScope {
        id: first
        anchors.fill: parent
        visible: !page.here
        readonly property var spoken: [qsTr("Choose a place"), ...about]
        readonly property var about: [qsTr("The weather for your town"), qsTr("The forecast comes from the Norwegian Meteorological Institute, which makes it for the whole world. It is told the position of the town you choose, to about a kilometre, and it sees and keeps this device's internet address. It needs no account, and nothing is sent before you choose a place.")]
        Keys.onPressed: event => {
            if (press.isOk(event.key)) { event.accepted = true; if (!event.isAutoRepeat) page.choose() }
            else if (event.key === Qt.Key_Up || press.isBack(event.key)) { event.accepted = true; page.leave() }
        }
        Column {
            anchors { horizontalCenter: parent.horizontalCenter; verticalCenter: parent.verticalCenter; verticalCenterOffset: -40 * Look.u }
            width: Math.min(1100 * Look.u, parent.width - 2 * Look.side)
            spacing: 30 * Look.u
            Sign { visible: page.height > 700 * Look.u; anchors.horizontalCenter: parent.horizontalCenter; name: "weather-sun-cloud"; size: 130 * Look.u; colour: Look.accent }
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: first.about[0]; font { pixelSize: 48 * Look.u; weight: Font.Bold } }
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: first.about[1]; color: Look.dim; font.pixelSize: 28 * Look.u; lineHeight: 1.15 }
            Pill { anchors.horizontalCenter: parent.horizontalCenter; sign: "plus"; text: qsTr("Choose a place"); chosen: first.activeFocus; used: true; onPressed: page.choose() }
        }
    }

    // Everything can be higher than the screen when the letters are large: it moves with the remote.
    Flickable {
        id: view
        anchors.fill: parent
        visible: !!page.here
        contentHeight: all.height + 60 * Look.u
        clip: true
        interactive: false
        readonly property Item row: page.part === "hours" ? hours : page.part === "days" ? days : null
        // The last row brings along who made the forecast.
        contentY: !row ? 0 : Math.max(0, page.part === "days" ? contentHeight - height : Math.min(contentHeight - height, row.y + row.height + 40 * Look.u - height))
        Behavior on contentY { NumberAnimation { duration: Look.smooth; easing.type: Easing.OutCubic } }
        Column {
            id: all
            width: view.width
            spacing: 26 * Look.u

            ListView {
                id: places
                width: parent.width
                height: 72 * Look.u
                orientation: ListView.Horizontal
                interactive: false
                spacing: 14 * Look.u
                leftMargin: Look.side
                rightMargin: Look.side
                preferredHighlightBegin: Look.side
                preferredHighlightEnd: width - Look.side
                highlightRangeMode: ListView.ApplyRange
                highlightMoveDuration: Look.smooth
                highlightMoveVelocity: -1
                keyNavigationEnabled: false
                readonly property var list: [...weather.places.map(one => ({ name: one.name, time: one.time })), ...(weather.places.length < 8 ? [{ name: "", time: "" }] : [])]
                // A number, so that the row isn't made anew each minute.
                model: list.length
                property bool onPlus: false
                currentIndex: onPlus ? list.length - 1 : page.at
                readonly property var spoken: onPlus ? [qsTr("Add a place")] : page.here ? [page.here.name, page.here.about, page.here.time, ...(page.now ? [page.now.warm, page.now.says] : [status.text])] : []
                onActiveFocusChanged: if (!activeFocus) onPlus = false
                Keys.onPressed: event => {
                    const by = event.key === Qt.Key_Left ? -1 : event.key === Qt.Key_Right ? 1 : 0
                    if (by) {
                        event.accepted = true
                        const next = currentIndex + (place.rightToLeft ? -by : by)
                        if (next < 0 || next >= list.length) return
                        onPlus = !list[next].name
                        if (!onPlus) page.at = next
                    } else if (press.isOk(event.key) || event.key === Qt.Key_Menu) {
                        event.accepted = true
                        if (event.isAutoRepeat) return
                        if (onPlus) page.choose(); else page.options()
                    } else page.moved(event)
                }
                delegate: Pill {
                    required property int index
                    readonly property var one: places.list[index] || ({ name: "", time: "" })
                    sign: one.name ? "" : "plus"
                    text: one.name || (chosen || weather.places.length < 2 ? qsTr("Add a place") : "")
                    more: one.time
                    chosen: places.activeFocus && ListView.isCurrentItem
                    used: one.name !== "" && index === page.at
                    onPressed: { places.forceActiveFocus(); if (one.name) page.at = index; else page.choose() }
                }
            }

            Item {
                id: top
                width: parent.width
                height: Math.max(big.height, facts.height)
                Row {
                    id: big
                    anchors { left: parent.left; leftMargin: Look.side }
                    spacing: 44 * Look.u
                    Sign { visible: !!page.now; anchors.verticalCenter: parent.verticalCenter; name: page.now ? page.now.sign : ""; size: 160 * Look.u }
                    Line { visible: !!page.now; anchors.verticalCenter: parent.verticalCenter; text: page.now ? page.now.warm : ""; font { pixelSize: 160 * Look.u; weight: Font.Light; letterSpacing: -4 * Look.u } }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(560 * Look.u, top.width - 2 * Look.side - (page.now ? 560 * Look.u : 0))
                        spacing: 6 * Look.u
                        Words { width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 2; text: page.now ? page.now.says : page.here ? page.here.name : ""; font { pixelSize: 44 * Look.u; weight: Font.Bold } }
                        Words { width: parent.width; text: page.here ? page.here.about : ""; color: Look.dim; font.pixelSize: 28 * Look.u }
                        Words {
                            id: status
                            width: parent.width
                            visible: text !== ""
                            wrapMode: Text.Wrap
                            color: Look.accent
                            font.pixelSize: 26 * Look.u
                            text: !page.here ? "" : page.here.known ? page.here.fetched || "" : page.here.looking ? qsTr("Asking for the forecast…") : page.here.failed ? qsTr("There is no forecast now. Is this device online? It is tried again by itself.") : ""
                        }
                    }
                }
                Column {
                    id: facts
                    anchors { right: parent.right; rightMargin: Look.side; verticalCenter: big.verticalCenter }
                    // Beside the rest only where there is room.
                    visible: !!page.now && page.width > 1560 * Look.u
                    spacing: 16 * Look.u
                    Repeater {
                        model: !page.now ? [] : [{ sign: "up", text: page.now.high, more: page.now.low, second: "down" }, { sign: "weather-wind", text: page.now.wind }, { sign: "weather-drop", text: page.now.damp }, { sign: "weather-rain", text: page.now.rain }].filter(one => one.text)
                        Row {
                            required property var modelData
                            spacing: 16 * Look.u
                            Sign { name: parent.modelData.sign; colour: Look.dim; size: 36 * Look.u; anchors.verticalCenter: parent.verticalCenter }
                            Line { text: parent.modelData.text; font { pixelSize: 30 * Look.u; weight: Font.Medium } anchors.verticalCenter: parent.verticalCenter }
                            Sign { visible: !!parent.modelData.second; name: parent.modelData.second || ""; colour: Look.dim; size: 36 * Look.u; anchors.verticalCenter: parent.verticalCenter }
                            Line { visible: !!parent.modelData.more; text: parent.modelData.more || ""; font { pixelSize: 30 * Look.u; weight: Font.Medium } anchors.verticalCenter: parent.verticalCenter }
                        }
                    }
                }
            }

            Strip {
                id: hours
                width: parent.width
                visible: list.length > 0
                list: page.now ? page.here.hours : []
                wide: 124 * Look.u
                high: 214 * Look.u
                says: one => [one.time, one.says, one.warm, one.rain]
                onKey: event => page.moved(event)
                delegateInside: Column {
                    property var one: ({})
                    property bool chosen: false
                    spacing: 12 * Look.u
                    Line { anchors.horizontalCenter: parent.horizontalCenter; text: parent.one.time || ""; color: parent.chosen ? Look.onLight : Look.dim; font { pixelSize: 24 * Look.u; weight: Font.Medium; features: { "tnum": 1 } } }
                    Sign { anchors.horizontalCenter: parent.horizontalCenter; name: parent.one.sign || ""; size: 54 * Look.u; colour: parent.chosen ? Look.onLight : Look.text }
                    Line { anchors.horizontalCenter: parent.horizontalCenter; text: parent.one.warm || ""; color: parent.chosen ? Look.onLight : Look.text; font { pixelSize: 32 * Look.u; weight: Font.DemiBold } }
                    Line { anchors.horizontalCenter: parent.horizontalCenter; text: parent.one.rain || " "; color: parent.chosen ? Look.onLight : "#8cc4f5"; font.pixelSize: 22 * Look.u }
                }
            }
            Strip {
                id: days
                width: parent.width
                visible: list.length > 0
                list: page.now ? page.here.days : []
                readonly property var spokenTitle: qsTr("OK shows the whole day.")
                wide: Math.max(154 * Look.u, (page.width - 2 * Look.side - (list.length - 1) * 14 * Look.u) / Math.max(1, list.length))
                high: 264 * Look.u
                says: one => [one.whole, one.says, qsTr("%1 to %2").arg(one.low).arg(one.high), one.rain]
                onKey: event => {
                    if (!press.isOk(event.key)) return page.moved(event)
                    event.accepted = true
                    if (!event.isAutoRepeat && list[currentIndex]) page.open(list[currentIndex].date)
                }
                delegateInside: Column {
                    property var one: ({})
                    property bool chosen: false
                    spacing: 12 * Look.u
                    Line { anchors.horizontalCenter: parent.horizontalCenter; text: parent.one.name || ""; color: parent.chosen ? Look.onLight : Look.text; font { pixelSize: 28 * Look.u; weight: Font.DemiBold } }
                    Sign { anchors.horizontalCenter: parent.horizontalCenter; name: parent.one.sign || ""; size: 70 * Look.u; colour: parent.chosen ? Look.onLight : Look.text }
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 14 * Look.u
                        Line { text: parent.parent.one.high || ""; color: parent.parent.chosen ? Look.onLight : Look.text; font { pixelSize: 34 * Look.u; weight: Font.DemiBold } }
                        Line { text: parent.parent.one.low || ""; color: parent.parent.chosen ? Look.onLight : Look.dim; font.pixelSize: 34 * Look.u }
                    }
                    Line { anchors.horizontalCenter: parent.horizontalCenter; text: parent.one.rain || " "; color: parent.chosen ? Look.onLight : "#8cc4f5"; font.pixelSize: 24 * Look.u }
                }
            }
            // Its licence asks for the name of who made it, where it is shown.
            Item {
                width: parent.width
                height: maker.height
                visible: !!page.now
                Words { id: maker; anchors { left: parent.left; leftMargin: Look.side } text: qsTr("Forecast: %1").arg("MET Norway"); color: Look.dim; font.pixelSize: 22 * Look.u }
                Words { anchors { right: parent.right; rightMargin: Look.side } visible: days.activeFocus; text: qsTr("OK shows the whole day."); color: Look.dim; font.pixelSize: 22 * Look.u }
            }
        }
    }

    function options() {
        const which = at, name = here.name
        ask({ title: name, text: here.about, choices: [
            ...(here.known ? [] : [{ label: qsTr("Try it again"), sign: "restart", run: () => weather.look(true) }]),
            ...(which > 0 ? [{ label: qsTr("Put it first"), sign: "left", about: qsTr("The first place is the one that the home screen can show."), run: () => { weather.putFirst(which); at = 0 } }] : []),
            { label: qsTr("Remove it"), sign: "delete", run: () => { weather.remove(which); at = Math.max(0, Math.min(which, weather.places.length - 1)); enter() } }] })
    }
}
