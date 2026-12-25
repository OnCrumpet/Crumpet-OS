// The weather of one place: now, by the hour and by the day.
import QtQuick
import "../ui"
import "../phone" as Phone

Flickable {
    id: page
    property var here: null
    readonly property var now: here && here.known ? here.now : null
    contentHeight: all.height + 40 * Look.u
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    component Card: Rectangle { radius: 20 * Look.u; color: "#14ffffff"; border { width: Look.contrast ? 1 : 0; color: Look.line } }
    // As high in every script: Arabic and Hindi letters come from fonts with higher lines.
    component Line: Words { lineHeightMode: Text.FixedHeight; lineHeight: Math.round(font.pixelSize * 1.25) }

    Column {
        id: all
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(page.width - 32 * Look.u, 560 * Look.u)
        spacing: 14 * Look.u

        Column {
            visible: !!page.now
            width: parent.width
            topPadding: 10 * Look.u
            bottomPadding: 6 * Look.u
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 16 * Look.u
                Sign { anchors.verticalCenter: parent.verticalCenter; name: page.now ? page.now.sign : ""; size: 84 * Look.u }
                Words { text: page.now ? page.now.warm : ""; font { pixelSize: 88 * Look.u; weight: Font.Light; letterSpacing: -2 * Look.u } }
            }
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: page.now ? page.now.says : ""; font { pixelSize: 21 * Look.u; weight: Font.DemiBold } }
            Words { width: parent.width; visible: text !== ""; horizontalAlignment: Text.AlignHCenter; text: page.here && page.here.fetched || ""; color: Look.accent; font.pixelSize: 14 * Look.u }
        }
        // What there is instead of a forecast.
        Words {
            visible: !page.now && text !== ""
            width: parent.width
            topPadding: 60 * Look.u
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: Look.dim
            font.pixelSize: 16 * Look.u
            text: !page.here ? "" : page.here.looking ? qsTr("Asking for the forecast…") : page.here.failed ? qsTr("There is no forecast now. Is this device online? It is tried again by itself.") : ""
        }
        Phone.Choices {
            visible: !page.now && !!page.here && page.here.failed && !page.here.looking
            width: parent.width
            height: contentHeight
            list: [{ label: qsTr("Try it again"), sign: "restart", run: () => weather.look(true) }]
        }

        Repeater {
            model: !page.now ? [] : [[{ sign: "up", text: page.now.high }, { sign: "down", text: page.now.low }],
                [{ sign: "weather-wind", text: page.now.wind }, { sign: "weather-drop", text: page.now.damp }, { sign: "weather-rain", text: page.now.rain }].filter(one => one.text)].filter(row => row.length)
            Row {
                required property var modelData
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 20 * Look.u
                Repeater {
                    model: parent.modelData
                    Row {
                        required property var modelData
                        spacing: 5 * Look.u
                        Sign { anchors.verticalCenter: parent.verticalCenter; name: parent.modelData.sign; size: 18 * Look.u; colour: Look.dim }
                        Line { text: parent.modelData.text; font { pixelSize: 15 * Look.u; weight: Font.Medium } }
                    }
                }
            }
        }

        Card {
            visible: !!page.now && page.here.hours.length > 0
            width: parent.width
            height: 122 * Look.u
            ListView {
                anchors.fill: parent
                orientation: ListView.Horizontal
                leftMargin: 8 * Look.u
                rightMargin: 8 * Look.u
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: page.now ? page.here.hours.length : 0
                delegate: Item {
                    id: hour
                    required property int index
                    readonly property var one: page.now && page.here.hours[index] || ({})
                    width: Math.max(56 * Look.u, time.implicitWidth + 12 * Look.u)
                    height: ListView.view.height
                    Accessible.role: Accessible.ListItem
                    Accessible.name: [one.time, one.says, one.warm, one.rain].filter(part => part).join(", ")
                    Column {
                        anchors.centerIn: parent
                        spacing: 6 * Look.u
                        Line { id: time; anchors.horizontalCenter: parent.horizontalCenter; text: hour.one.time || ""; color: Look.dim; font { pixelSize: 13 * Look.u; weight: Font.Medium; features: { "tnum": 1 } } }
                        Sign { anchors.horizontalCenter: parent.horizontalCenter; name: hour.one.sign || ""; size: 28 * Look.u }
                        Line { anchors.horizontalCenter: parent.horizontalCenter; text: hour.one.warm || ""; font { pixelSize: 17 * Look.u; weight: Font.DemiBold } }
                        Line { anchors.horizontalCenter: parent.horizontalCenter; text: hour.one.rain || " "; color: "#8cc4f5"; font.pixelSize: 12 * Look.u }
                    }
                }
            }
        }
        Card {
            visible: !!page.now
            width: parent.width
            height: days.height + 16 * Look.u
            Column {
                id: days
                y: 8 * Look.u
                width: parent.width
                Repeater {
                    model: page.now ? page.here.days.length : 0
                    Item {
                        id: day
                        required property int index
                        readonly property var one: page.now && page.here.days[index] || ({})
                        width: parent.width
                        height: 46 * Look.u
                        Accessible.role: Accessible.ListItem
                        Accessible.name: [one.whole, one.says, qsTr("%1 to %2").arg(one.low).arg(one.high), one.rain].filter(part => part).join(", ")
                        Line { anchors { left: parent.left; leftMargin: 16 * Look.u; right: sky.left; rightMargin: 8 * Look.u; verticalCenter: parent.verticalCenter } text: day.one.whole || ""; font { pixelSize: 16 * Look.u; weight: Font.Medium } }
                        Line { anchors { right: sky.left; rightMargin: 10 * Look.u; verticalCenter: parent.verticalCenter } text: day.one.rain || ""; color: "#8cc4f5"; font.pixelSize: 13 * Look.u; visible: x > 130 * Look.u || place.rightToLeft }
                        Sign { id: sky; anchors { right: warm.left; rightMargin: 14 * Look.u; verticalCenter: parent.verticalCenter } name: day.one.sign || ""; size: 26 * Look.u }
                        Row {
                            id: warm
                            anchors { right: parent.right; rightMargin: 16 * Look.u; verticalCenter: parent.verticalCenter }
                            Line { width: 44 * Look.u; horizontalAlignment: Text.AlignRight; text: day.one.low || ""; color: Look.dim; font { pixelSize: 16 * Look.u; features: { "tnum": 1 } } }
                            Line { width: 44 * Look.u; horizontalAlignment: Text.AlignRight; text: day.one.high || ""; font { pixelSize: 16 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } } }
                        }
                    }
                }
            }
        }
        // Its licence asks for the name of who made it, where it is shown.
        Words { visible: !!page.now; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: qsTr("Forecast: %1").arg("MET Norway"); color: Look.dim; font.pixelSize: 12.5 * Look.u }
    }
}
