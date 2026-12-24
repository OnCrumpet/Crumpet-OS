// How full the battery is. This is in a file of its own because the module comes with Plasma: where
// it is missing, only this is left out.
import QtQuick
import org.kde.plasma.workspace.dbus as DBus

Row {
    id: battery
    readonly property var now: upower.properties
    readonly property int full: Math.round(Number(now.Percentage) || 0)
    readonly property bool charging: Number(now.State) === 1 || Number(now.State) === 4
    visible: Boolean(now.IsPresent)
    spacing: 7 * Look.u
    Accessible.role: Accessible.StaticText
    Accessible.name: charging ? Say.it("Battery %1 percent, charging").arg(full) : Say.it("Battery %1 percent").arg(full)

    DBus.Properties {
        id: upower
        busType: DBus.BusType.System
        service: "org.freedesktop.UPower"
        path: "/org/freedesktop/UPower/devices/DisplayDevice"
        iface: "org.freedesktop.UPower.Device"
    }
    Image {
        visible: battery.charging
        anchors.verticalCenter: parent.verticalCenter
        width: 15 * Look.u; height: width
        sourceSize: Qt.size(Math.ceil(width), Math.ceil(width))
        source: "signs/bolt.svg"
    }
    Rectangle {
        visible: !battery.charging
        anchors.verticalCenter: parent.verticalCenter
        width: 24 * Look.u; height: 12 * Look.u; radius: 3.5 * Look.u
        color: "transparent"
        border { width: 1.4 * Look.u; color: Look.dim }
        Rectangle {
            x: 3 * Look.u; y: x
            width: Math.max(2 * Look.u, (parent.width - 2 * x) * battery.full / 100); height: parent.height - 2 * y
            radius: 1.5 * Look.u
            color: battery.full <= 15 ? Look.bad : Look.dim
        }
    }
    Words { text: battery.full + " %"; color: Look.dim; font.pixelSize: 15 * Look.u }
}
