// The places, the units, the home screen, and where the weather comes from.
import QtQuick
import "../ui"
import "../phone" as Phone

Item {
    id: page
    signal add
    signal chosen(int index)
    signal ask(var what)
    property bool shown: false
    onShownChanged: if (shown) lines.positionViewAtBeginning()
    function options(index) {
        const one = weather.places[index]
        ask({ title: one.name, text: one.about, choices: [
            { label: qsTr("Weather"), sign: "weather-sun-cloud", run: () => chosen(index) },
            ...(index > 0 ? [{ label: qsTr("Put it first"), sign: "up", about: qsTr("The first place is the one that the home screen can show."), run: () => weather.putFirst(index) }] : []),
            { label: qsTr("Remove it"), sign: "delete", run: () => { weather.remove(index); if (!weather.places.length) shown = false } }] })
    }
    Round { id: back; anchors { left: parent.left; leftMargin: 12 * Look.u } y: 16 * Look.u; sign: place.rightToLeft ? "right" : "left"; label: qsTr("Back"); onPressed: page.shown = false }
    Words { anchors { left: back.right; leftMargin: 8 * Look.u; right: parent.right; rightMargin: 20 * Look.u; verticalCenter: back.verticalCenter } text: qsTr("Settings"); font { pixelSize: 26 * Look.u; weight: Font.Bold; letterSpacing: -0.4 * Look.u } }
    Phone.Choices {
        id: lines
        anchors { top: back.bottom; topMargin: 16 * Look.u; bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
        width: Math.min(parent.width - 32 * Look.u, 560 * Look.u)
        list: [
            { kind: "head", label: qsTr("Places") },
            ...weather.places.map((one, index) => ({ label: one.name, about: one.about, says: one.known ? one.now.warm : "", sign: one.known ? one.now.sign : "weather-cloud", run: () => page.options(index) })),
            ...(weather.places.length < 8 ? [{ label: qsTr("Add a place"), sign: "plus", run: () => page.add() }] : []),
            { kind: "head", label: qsTr("Settings") },
            ...(homeCanShow ? [{ kind: "switch", label: qsTr("Weather on the home screen"), sign: "home", value: weather.onHome, run: () => weather.onHome = !weather.onHome,
                about: qsTr("Beside the time, for your first place. The forecast is then asked for about once an hour while the home screen is shown, and not only in this app.") }] : []),
            { label: qsTr("Temperature"), sign: "weather-sun", says: weather.fahrenheit ? "°F" : "°C", run: () => weather.fahrenheit = !weather.fahrenheit },
            { label: qsTr("Wind"), sign: "weather-wind", says: qsTr(weather.wind), run: () => weather.wind = ({ "km/h": "mph", "mph": "m/s", "m/s": "km/h" })[weather.wind] },
            { kind: "head", label: qsTr("Where it comes from") },
            { kind: "says", label: qsTr("Weather: MET Norway, the Norwegian Meteorological Institute"),
              about: qsTr("Under the licence CC BY 4.0. This app rounds the numbers and sums them up by day. For each of your places the institute is told its position, to about a kilometre, and it sees and keeps this device's internet address.") },
            { kind: "says", label: qsTr("Towns: GeoNames"), about: qsTr("Under the licence CC BY 4.0. The list is on this device, so what you type to find a town is sent to nobody.") }
        ]
    }
}
