// An app is on its way: said at once, since a big one takes seconds.
import QtQuick
import org.kde.layershell as LayerShell
import "../ui"

Window {
    id: starting
    readonly property bool shown: !!apps.starting.id
    property var app: ({})
    Connections { target: apps; function onStartingChanged() { if (apps.starting.id) starting.app = apps.starting } }
    transientParent: null
    LayerShell.Window.scope: "crumpet-starting"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    title: "Crumpet starting"
    color: "transparent"
    visible: shown || cover.opacity > 0
    Rectangle {
        id: cover
        anchors.fill: parent
        opacity: starting.shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.darker(starting.app.colour || Look.surface, 1.2) }
            GradientStop { position: 1; color: Look.ground }
        }
        Column {
            anchors.centerIn: parent
            spacing: 18 * Look.u
            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 96 * Look.u; height: width
                sourceSize: Qt.size(288, 288)
                source: starting.app.icon ? Look.icon(starting.app.icon) : ""
                scale: starting.shown ? 1 : 0.7
                Behavior on scale { NumberAnimation { duration: Look.smooth; easing.type: Easing.OutBack } }
            }
            Words { anchors.horizontalCenter: parent.horizontalCenter; text: starting.app.name || ""; font { pixelSize: 19 * Look.u; weight: Font.DemiBold } }
        }
    }
}
