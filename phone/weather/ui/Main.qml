// The weather with a finger: a page for each place, side by side, and one for the places and the
// settings. Lines and questions look as in the phone's own settings, whose parts these are.
import QtQuick
import "../ui"
import "../phone" as Phone

Window {
    id: window
    title: qsTr("Weather")
    visible: true
    visibility: Window.Maximized
    color: Look.ground
    width: 390
    height: 780
    // Lying down the page is as wide as the screen, but its letters stay as large.
    Phone.Size { wide: Math.min(window.width, window.height * 1.1) }
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true

    readonly property var here: weather.places[pages.currentIndex] || null
    readonly property string sign: here && here.known ? here.now.sign : ""
    // The light behind the page is that of the sky.
    readonly property color light: sign === "weather-sun" ? "#2f6ea8" : sign === "weather-sun-cloud" ? "#37658f" : sign === "weather-night" ? "#232a5c" : sign === "weather-night-cloud" ? "#2a3050"
        : sign === "weather-thunder" ? "#4a3a66" : sign === "weather-snow" || sign === "weather-sleet" ? "#4a6478" : sign ? "#384b5c" : "#2a3346"
    Image { anchors.fill: parent; visible: !Look.contrast; sourceSize.width: 640; source: "image://glow/" + window.light.toString().slice(-6) }

    function goTo(index) { places.shown = false; pages.positionViewAtIndex(index, ListView.SnapPosition); pages.currentIndex = index }
    function back() {
        if (sheet.shown) sheet.leave()
        else if (towns.shown) towns.leave()
        else if (places.shown) places.shown = false
        else window.close()
    }
    Shortcut { sequences: ["Escape", "Back"]; onActivated: window.back() }
    // An app stays open for days on a phone. Nobody is asked for a forecast that nobody sees.
    onActiveChanged: weather.rest(!active)

    Item {
        anchors.fill: parent
        visible: !towns.shown && !places.shown
        ListView {
            id: pages
            anchors { left: parent.left; right: parent.right; top: head.bottom; bottom: parent.bottom; bottomMargin: count > 1 ? 24 * Look.u : 0 }
            visible: count > 0
            orientation: ListView.Horizontal
            snapMode: ListView.SnapOneItem
            highlightRangeMode: ListView.StrictlyEnforceRange
            highlightMoveDuration: Look.smooth
            boundsBehavior: Flickable.StopAtBounds
            // A number, so that the pages aren't made anew each minute.
            model: weather.places.length
            delegate: Sky {
                required property int index
                width: pages.width
                height: pages.height
                here: weather.places[index] || null
            }
        }
        Item {
            id: head
            width: parent.width
            height: 64 * Look.u
            visible: !!window.here
            Column {
                anchors { left: parent.left; leftMargin: 20 * Look.u; right: more.left; rightMargin: 10 * Look.u; verticalCenter: parent.verticalCenter }
                Words { width: parent.width; text: window.here ? window.here.name : ""; font { pixelSize: 24 * Look.u; weight: Font.Bold } }
                Words { width: parent.width; text: window.here ? [window.here.about, window.here.time].filter(one => one).join(" · ") : ""; color: Look.dim; font.pixelSize: 14 * Look.u }
            }
            Round { id: more; anchors { right: parent.right; rightMargin: 12 * Look.u; verticalCenter: parent.verticalCenter } sign: "settings"; label: qsTr("Settings"); onPressed: places.shown = true }
        }
        // Which of the places this is.
        Row {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 8 * Look.u }
            visible: pages.count > 1
            spacing: 7 * Look.u
            Repeater {
                model: pages.count
                Rectangle { required property int index; width: 7 * Look.u; height: width; radius: width / 2; color: index === pages.currentIndex ? Look.text : "#50ffffff" }
            }
        }

        // Before a place was chosen. What is sent, and to whom, is said before anything is.
        Flickable {
            anchors.fill: parent
            visible: !window.here
            contentHeight: Math.max(height, first.height + 60 * Look.u)
            boundsBehavior: Flickable.StopAtBounds
            Column {
                id: first
                anchors.centerIn: parent
                width: Math.min(parent.width - 48 * Look.u, 480 * Look.u)
                spacing: 18 * Look.u
                Sign { anchors.horizontalCenter: parent.horizontalCenter; name: "weather-sun-cloud"; size: 92 * Look.u; colour: Look.accent }
                Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: qsTr("The weather for your town"); font { pixelSize: 26 * Look.u; weight: Font.Bold } }
                Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; color: Look.dim; font.pixelSize: 15 * Look.u; lineHeight: 1.15
                    text: qsTr("The forecast comes from the Norwegian Meteorological Institute, which makes it for the whole world. It is told the position of the town you choose, to about a kilometre, and it sees and keeps this device's internet address. It needs no account, and nothing is sent before you choose a place.") }
                Rectangle {
                    width: parent.width; height: 54 * Look.u; radius: 15 * Look.u
                    color: choose.pressed ? Look.accent : Look.deepAccent
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Choose a place")
                    Accessible.onPressAction: towns.open()
                    Words { anchors.centerIn: parent; text: qsTr("Choose a place"); color: "white"; font { pixelSize: 17 * Look.u; weight: Font.DemiBold } }
                    TapHandler { id: choose; onTapped: towns.open() }
                }
            }
        }
    }
    Places { id: places; anchors.fill: parent; visible: shown && !towns.shown; onAdd: towns.open(); onChosen: index => window.goTo(index); onAsk: what => sheet.ask(what) }
    Search { id: towns; anchors.fill: parent; onDone: index => window.goTo(index) }
    Phone.Ask { id: sheet; anchors.fill: parent }
}
