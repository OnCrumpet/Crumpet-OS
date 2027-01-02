// The power button, held.
import QtQuick
import org.kde.layershell as LayerShell
import "../ui"

Window {
    id: menu
    transientParent: null
    LayerShell.Window.scope: "crumpet-power"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: -1
    title: "Crumpet power"
    color: "transparent"
    visible: false
    function open() { visible = true }
    function close() { visible = false }
    Rectangle { anchors.fill: parent; color: "#e605070b"; MouseArea { anchors.fill: parent; onClicked: menu.close() } }
    Grid {
        anchors.centerIn: parent
        columns: menu.width > menu.height ? 3 : 1
        spacing: 22 * Look.u
        Repeater {
            model: [
                { label: qsTr("Turn off"), sign: "power", run: () => device.turnOff() },
                { label: qsTr("Restart"), sign: "restart", run: () => device.restart() },
                { label: qsTr("Lock"), sign: "lock", run: () => power.lock() }
            ]
            Column {
                id: one
                required property var modelData
                spacing: 9 * Look.u
                Accessible.role: Accessible.Button
                Accessible.name: modelData.label
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 78 * Look.u; height: width; radius: width / 2
                    color: tap.pressed ? Look.deepAccent : "#262d3b"
                    Sign { anchors.centerIn: parent; name: one.modelData.sign; size: 32 * Look.u }
                    TapHandler { id: tap; onTapped: { menu.close(); one.modelData.run() } }
                }
                Words { width: 160 * Look.u; horizontalAlignment: Text.AlignHCenter; text: one.modelData.label; font { pixelSize: 15 * Look.u; weight: Font.Medium } }
            }
        }
    }
}
