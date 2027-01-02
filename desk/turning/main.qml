// One button. It is not there on a computer that cannot turn its screen, and waits behind the arrow while a laptop is used as one.
// All of it has to be in this file: Plasma gives `Plasmoid` to no other.
import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid

PlasmoidItem {
    id: lock
    readonly property var turning: Plasmoid.turning
    // Gone before this is, when Plasma ends.
    readonly property bool locked: turning?.locked ?? false
    function press() { turning.locked = !locked }

    Plasmoid.title: qsTr("Turn with the computer")
    Plasmoid.icon: locked ? Screen.width < Screen.height ? "rotation-locked-portrait-symbolic" : "rotation-locked-landscape-symbolic" : "rotation-allowed-symbolic"
    Plasmoid.status: !turning?.able ? PlasmaCore.Types.HiddenStatus : locked || Kirigami.Settings.tabletMode ? PlasmaCore.Types.ActiveStatus : PlasmaCore.Types.PassiveStatus
    Plasmoid.onActivated: press()
    toolTipMainText: Plasmoid.title
    toolTipSubText: locked ? qsTr("Off: the picture stays as it is. Press to let it turn.") : qsTr("On, while it is used as a tablet. Press to keep the picture as it is.")

    // The button itself, made as KDE's for its on-screen keyboard is: there is nothing to open.
    preferredRepresentation: fullRepresentation
    fullRepresentation: Kirigami.Icon {
        source: Plasmoid.icon
        active: mouse.containsMouse
        activeFocusOnTab: true
        Keys.onPressed: event => {
            if (![Qt.Key_Space, Qt.Key_Enter, Qt.Key_Return, Qt.Key_Select].includes(event.key)) return
            event.accepted = true // Or the tray takes it as well.
            lock.press()
        }
        Accessible.role: Accessible.Button
        Accessible.name: lock.toolTipMainText
        Accessible.description: lock.toolTipSubText
        MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; onClicked: lock.press() }
    }
    Connections { target: lock.turning; function onCouldNot(why) { console.warn("The screen could not be changed:", why) } }
}
