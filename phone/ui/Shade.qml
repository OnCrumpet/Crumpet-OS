// Pulled down from the top, over everything: switches, how bright and how loud, and what apps said.
import QtQuick
import org.kde.layershell as LayerShell
import "../ui"

Window {
    id: shade
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true
    property var news: []
    property bool quiet: false
    property real openness: 0
    property bool held: false
    signal quieter(bool quiet)
    signal settings(string section)
    signal answered(var item, string key)
    signal dropped(var item)
    signal droppedAll
    signal off
    transientParent: null
    LayerShell.Window.scope: "crumpet-shade"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    // The app under it keeps the keyboard, so that a film goes on.
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.margins.bottom: Math.round(22 * Look.u)  // The strip stays free
    title: "Crumpet shade"
    color: "transparent"
    visible: held || openness > 0

    Behavior on openness { enabled: !shade.held; NumberAnimation { duration: Look.smooth; easing.type: Easing.OutCubic } }
    function pull(way) { held = true; openness = Math.max(0, Math.min(1, way / (height * 0.55))) }
    /// Whether it stays open when a finger that brought it this far lets go. The lesson asks for the same.
    function stays(openness, speed) { return speed > 250 || (openness > 0.3 && speed > -250) }
    function settle(speed) { held = false; openness = stays(openness, speed) ? 1 : 0 }
    function show() { held = false; openness = 1 }
    function hide() { held = false; openness = 0 }
    onVisibleChanged: if (visible) network.look()

    Rectangle { anchors.fill: parent; color: "#b305070b"; opacity: shade.openness; MouseArea { anchors.fill: parent; onClicked: shade.hide() } }
    Rectangle {
        id: panel
        // Between what is cut out of the screen at its sides.
        anchors { horizontalCenter: parent.horizontalCenter; horizontalCenterOffset: (cutout.left - cutout.right) / 2 }
        // On its side, a phone is too low for all of it: what apps said goes beside the switches.
        readonly property bool wide: shade.width > shade.height
        readonly property real column: (width - (wide ? 58 : 36) * Look.u) / (wide ? 2 : 1)
        width: Math.min(parent.width - cutout.left - cutout.right, (wide ? 820 : 480) * Look.u)
        height: Math.min(Math.max(inside.y + inside.height, news.y + news.height) + 26 * Look.u, shade.height - 20 * Look.u)
        y: -height * (1 - shade.openness)
        color: "#f7101420"
        radius: 28 * Look.u
        topLeftRadius: 0; topRightRadius: 0
        clip: true
        MouseArea { anchors.fill: parent }
        DragHandler {
            target: null
            xAxis.enabled: false
            onActiveTranslationChanged: if (active) { shade.held = true; shade.openness = Math.max(0, Math.min(1, 1 + activeTranslation.y / panel.height)) }
            onActiveChanged: if (!active) { shade.held = false; shade.openness = centroid.velocity.y < -250 || shade.openness < 0.7 ? 0 : 1 }
        }
        Column {
            id: inside
            x: 18 * Look.u; y: Math.max(16 * Look.u, cutout.top + 6 * Look.u)
            width: panel.column
            spacing: 14 * Look.u
            Item {
                width: parent.width; height: Math.max(58 * Look.u, now.height)
                Column {
                    id: now
                    anchors.left: parent.left
                    Words { anchors.left: parent.left; text: device.time; font { pixelSize: 34 * Look.u; weight: Font.DemiBold; letterSpacing: -0.5 * Look.u; features: { "tnum": 1 } } }
                    Words { anchors.left: parent.left; text: device.date + (battery.works && battery.minutes > 0 ? "  ·  " + (battery.charging ? qsTr("full in %1") : qsTr("%1 left")).arg(shade.hours(battery.minutes)) : ""); color: Look.dim; font.pixelSize: 13.5 * Look.u }
                }
                Row {
                    anchors { right: parent.right; top: parent.top; topMargin: 4 * Look.u }
                    spacing: 10 * Look.u
                    component Round: Rectangle {
                        property string sign
                        property string label
                        signal pressed
                        width: 42 * Look.u; height: width; radius: width / 2
                        color: touching.pressed ? "#3b455a" : "#262d3b"
                        Accessible.role: Accessible.Button
                        Accessible.name: label
                        Sign { anchors.centerIn: parent; name: parent.sign; size: 21 * Look.u }
                        TapHandler { id: touching; onTapped: parent.pressed() }
                    }
                    Round { sign: "settings"; label: qsTr("Settings"); onPressed: { shade.hide(); shade.settings("") } }
                    Round { sign: "power"; label: qsTr("Turn off"); onPressed: { shade.hide(); shade.off() } }
                }
            }
            Grid {
                id: tiles
                width: parent.width
                columns: 2
                spacing: 10 * Look.u
                Repeater {
                    model: shade.switches
                    Rectangle {
                        id: tile
                        required property var modelData
                        width: (tiles.width - tiles.spacing) / 2
                        height: 60 * Look.u
                        radius: 18 * Look.u
                        color: modelData.on ? Look.deepAccent : "#262d3b"
                        opacity: tap.pressed ? 0.75 : 1
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.label
                        Sign { id: sign; anchors { left: parent.left; leftMargin: 15 * Look.u; verticalCenter: parent.verticalCenter } name: tile.modelData.sign; size: 23 * Look.u; colour: "white" }
                        Column {
                            anchors { left: sign.right; leftMargin: 12 * Look.u; right: parent.right; rightMargin: 10 * Look.u; verticalCenter: parent.verticalCenter }
                            Words { width: parent.width; text: tile.modelData.label; color: "white"; font { pixelSize: 14.5 * Look.u; weight: Font.DemiBold } }
                            Words { width: parent.width; visible: text !== ""; text: tile.modelData.says || ""; color: tile.modelData.on ? "#ffe6d8" : Look.dim; font.pixelSize: 12.5 * Look.u }
                        }
                        TapHandler { id: tap; onTapped: tile.modelData.run(); onLongPressed: if (tile.modelData.more) { shade.hide(); shade.settings(tile.modelData.more) } }
                    }
                }
            }
            Column {
                id: sliders
                parent: panel.wide ? beside : inside
                width: parent.width
                spacing: 14 * Look.u
                Slide { visible: lights.hasScreen; width: parent.width; height: 48 * Look.u; sign: "sun"; value: lights.screen; onMoved: value => lights.screen = value }
                Slide { visible: sound.works; width: parent.width; height: 48 * Look.u; sign: sound.muted ? "silent" : "sound"; off: sound.muted; value: sound.volume; onMoved: value => sound.set(value); onPressedSign: sound.mute() }
            }
        }
        Column {
            id: news
            x: panel.wide ? inside.x + inside.width + 22 * Look.u : inside.x
            y: panel.wide ? inside.y : inside.y + inside.height + 14 * Look.u
            width: panel.column
            spacing: 14 * Look.u
            Column { id: beside; width: parent.width } // The sliders, on its side
            Item {
                width: parent.width; height: 26 * Look.u
                Words { anchors { left: parent.left; verticalCenter: parent.verticalCenter } text: shade.news.length ? qsTr("Notifications") : qsTr("Nothing new"); color: Look.dim; font { pixelSize: 13.5 * Look.u; weight: Font.DemiBold } }
                Words {
                    visible: shade.news.length > 0
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    text: qsTr("Clear all"); color: Look.accent; font { pixelSize: 13.5 * Look.u; weight: Font.DemiBold }
                    TapHandler { margin: 12 * Look.u; onTapped: shade.droppedAll() }
                }
            }
            ListView {
                id: said
                visible: shade.news.length > 0
                width: parent.width
                height: Math.min(contentHeight, shade.height - news.y - y - 50 * Look.u)
                clip: true
                interactive: contentHeight > height
                spacing: 8 * Look.u
                model: shade.news
                delegate: News { required property var modelData; item: modelData; width: said.width; onAnswered: key => shade.answered(item, key); onDropped: shade.dropped(item) }
            }
        }
        Rectangle { anchors { bottom: parent.bottom; bottomMargin: 10 * Look.u; horizontalCenter: parent.horizontalCenter } width: 40 * Look.u; height: 4 * Look.u; radius: 2 * Look.u; color: "#40ffffff" }
    }

    function hours(minutes) { return minutes < 60 ? qsTr("%1 min").arg(minutes) : qsTr("%1 h %2 min").arg(Math.floor(minutes / 60)).arg(minutes % 60) }
    readonly property var switches: {
        const list = []
        if (network.hasWifi) list.push({ label: qsTr("Wi-Fi"), sign: "wifi-3", on: network.wifiOn, more: "network", run: () => network.wifiOn = !network.wifiOn,
            says: !network.wifiOn ? qsTr("Off") : network.joining ? qsTr("Connecting") : network.kind === "wifi" ? network.name : qsTr("Not connected") })
        else list.push({ label: qsTr("Network"), sign: network.kind === "cable" ? "cable" : "offline", on: network.kind !== "none", more: "network", run: () => { shade.hide(); shade.settings("network") },
            says: network.kind === "cable" ? qsTr("By cable") : qsTr("Not connected") })
        if (bluetooth.able) list.push({ label: qsTr("Bluetooth"), sign: "headphones", on: bluetooth.on, more: "bluetooth", run: () => bluetooth.turn(!bluetooth.on),
            says: !bluetooth.on ? qsTr("Off") : bluetooth.devices.filter(d => d.connected).map(d => d.name)[0] || qsTr("On") })
        list.push({ label: qsTr("Quiet"), sign: quiet ? "bell-off" : "bell", on: quiet, run: () => shade.quieter(!quiet), says: quiet ? qsTr("Nothing pops up") : qsTr("Off") })
        if (turning.able) list.push({ label: qsTr("Turning"), sign: "turning", on: !turning.locked, more: "screen", run: () => turning.locked = !turning.locked, says: turning.locked ? qsTr("Locked") : qsTr("Automatic") })
        if (lights.hasTorch) list.push({ label: qsTr("Torch"), sign: "torch", on: lights.torch, run: () => lights.torch = !lights.torch, says: lights.torch ? qsTr("On") : qsTr("Off") })
        list.push({ label: qsTr("Lock"), sign: "lock", on: false, says: qsTr("Now"), run: () => { shade.hide(); power.lock() } })
        if (list.length % 2) list.push({ label: qsTr("Less movement"), sign: "phone", on: device.calm, says: device.calm ? qsTr("On") : qsTr("Off"), run: () => device.calm = !device.calm })
        return list
    }
}
