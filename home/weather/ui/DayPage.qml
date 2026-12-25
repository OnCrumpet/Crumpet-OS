// One day of the forecast: by the hour as far as the source goes by the hour, then by six hours.
import QtQuick
import "../ui"

FocusScope {
    id: page
    property int at: 0                 // which place
    property string date
    signal done(string date)
    visible: false
    readonly property var here: weather.places[at] || null
    readonly property var day: here && here.known ? here.days.find(one => one.date === date) || null : null
    readonly property var facts: !day ? [] : [{ sign: "up", text: day.high, more: day.low }, { sign: "weather-wind", text: day.wind }, { sign: "weather-rain", text: day.rain }].filter(one => one.text)
    readonly property var spokenTitle: day ? [day.whole, here.name, day.says, qsTr("%1 to %2").arg(day.low).arg(day.high), day.wind, day.rain] : []
    function open(which, what) { at = which; date = what; visible = true; parts.forceActiveFocus() }
    function close() { visible = false; done(date) }
    // At midnight the day that was today is gone. Not while something rings over it, though: that
    // has the remote, and closing would take it away.
    function look() { if (visible && !day && activeFocus) close() }
    onDayChanged: look()
    onActiveFocusChanged: Qt.callLater(look)
    Press { id: press }

    Column {
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
        spacing: 40 * Look.u
        Row {
            anchors { left: parent.left; leftMargin: Look.side }
            spacing: 40 * Look.u
            Sign { anchors.verticalCenter: parent.verticalCenter; name: page.day ? page.day.sign : ""; size: 130 * Look.u }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: page.width - 2 * Look.side - 170 * Look.u
                spacing: 16 * Look.u
                Line { width: parent.width; text: page.day ? page.day.whole : ""; font { pixelSize: 64 * Look.u; weight: Font.Bold } }
                Line { width: parent.width; text: page.day ? page.day.says + " · " + page.here.name : ""; color: Look.dim; font.pixelSize: 32 * Look.u }
            }
        }
        Row {
            anchors { left: parent.left; leftMargin: Look.side }
            spacing: 56 * Look.u
            Repeater {
                model: page.facts
                Row {
                    required property var modelData
                    spacing: 16 * Look.u
                    Sign { name: parent.modelData.sign; colour: Look.dim; size: 40 * Look.u; anchors.verticalCenter: parent.verticalCenter }
                    Line { text: parent.modelData.text; font { pixelSize: 36 * Look.u; weight: Font.Medium } anchors.verticalCenter: parent.verticalCenter }
                    Sign { visible: !!parent.modelData.more; name: "down"; colour: Look.dim; size: 40 * Look.u; anchors.verticalCenter: parent.verticalCenter }
                    Line { visible: !!parent.modelData.more; text: parent.modelData.more || ""; font { pixelSize: 36 * Look.u; weight: Font.Medium } anchors.verticalCenter: parent.verticalCenter }
                }
            }
        }
        Strip {
            id: parts
            width: parent.width
            focus: true
            list: page.day ? page.day.parts : []
            // Six hours need more room for their name.
            wide: (list.some(one => !one.hour) ? 330 : 164) * Look.u
            high: 310 * Look.u
            says: one => [one.time, one.says, one.low ? qsTr("%1 to %2").arg(one.low).arg(one.high) : one.high, one.wind, one.rain]
            onKey: event => {
                if (!press.isBack(event.key)) return
                event.accepted = true
                if (!event.isAutoRepeat) page.close()
            }
            delegateInside: Column {
                id: part
                property var one: ({})
                property bool chosen: false
                spacing: 14 * Look.u
                Line { anchors.horizontalCenter: parent.horizontalCenter; text: part.one.time || ""; color: part.chosen ? Look.onLight : Look.dim; font { pixelSize: 26 * Look.u; weight: Font.Medium; features: { "tnum": 1 } } }
                Sign { anchors.horizontalCenter: parent.horizontalCenter; name: part.one.sign || ""; size: 64 * Look.u; colour: part.chosen ? Look.onLight : Look.text }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 14 * Look.u
                    Line { text: part.one.high || ""; color: part.chosen ? Look.onLight : Look.text; font { pixelSize: 36 * Look.u; weight: Font.DemiBold } }
                    Line { visible: !!part.one.low; text: part.one.low || ""; color: part.chosen ? Look.onLight : Look.dim; font.pixelSize: 36 * Look.u }
                }
                Line { anchors.horizontalCenter: parent.horizontalCenter; text: part.one.wind || " "; color: part.chosen ? Look.onLight : Look.text; font.pixelSize: 24 * Look.u }
                Line { anchors.horizontalCenter: parent.horizontalCenter; text: part.one.rain || " "; color: part.chosen ? Look.onLight : "#8cc4f5"; font.pixelSize: 24 * Look.u }
            }
        }
        Words { anchors { left: parent.left; leftMargin: Look.side } text: qsTr("Forecast: %1").arg("MET Norway"); color: Look.dim; font.pixelSize: 22 * Look.u }
    }
}
