// Units, the home screen, and where the weather comes from.
import QtQuick
import "../ui"

FocusScope {
    id: page
    signal leave
    function enter() { lines.forceActiveFocus() }
    Lines {
        id: lines
        focus: true
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; bottom: parent.bottom; bottomMargin: 40 * Look.u }
        width: Math.min(1200 * Look.u, parent.width - 2 * Look.side)
        list: [
            { label: qsTr("Weather on the home screen"), kind: "switch", value: weather.onHome, sign: "home", run: () => weather.onHome = !weather.onHome,
              about: qsTr("Beside the time, for your first place. The forecast is then asked for about once an hour while the home screen is shown, and not only in this app.") },
            { label: qsTr("Temperature"), sign: "weather-sun", says: weather.fahrenheit ? "°F" : "°C", run: () => weather.fahrenheit = !weather.fahrenheit },
            { label: qsTr("Wind"), sign: "weather-wind", says: qsTr(weather.wind), run: () => weather.wind = ({ "km/h": "mph", "mph": "m/s", "m/s": "km/h" })[weather.wind] },
            { kind: "head", label: qsTr("Where it comes from") },
            { kind: "says", label: qsTr("Weather: MET Norway, the Norwegian Meteorological Institute"),
              about: qsTr("Under the licence CC BY 4.0. This app rounds the numbers and sums them up by day. For each of your places the institute is told its position, to about a kilometre, and it sees and keeps this device's internet address.") },
            { kind: "says", label: qsTr("Towns: GeoNames"), about: qsTr("Under the licence CC BY 4.0. The list is on this device, so what you type to find a town is sent to nobody.") }
        ]
        onBack: page.leave()
        Keys.priority: Keys.BeforeItem
        Keys.onUpPressed: event => { if (currentIndex <= 0) page.leave(); else event.accepted = false }
    }
}
