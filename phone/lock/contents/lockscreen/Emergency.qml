// Opens the page for emergency calls, which lies over the lock screen (phone/emergency). In a file of its own because
// the module comes with Plasma: where it is missing, only this is left out. Plasma Mobile's lock screen shows it too,
// see ../../../session/emergency-in-plasma, so it uses nothing of LockScreen.qml.
import QtQuick
import org.kde.plasma.workspace.dbus as DBus

Key {
    id: emergency
    property bool failed: false
    width: Math.max(190 * Look.u, words.implicitWidth + 36 * Look.u)
    height: 48 * Look.u
    name: failed ? Say.it("That did not work. Try again.") : Say.it("Emergency call")
    label: name
    onPressed: {
        const reply = DBus.SessionBus.asyncCall({
            service: "org.freedesktop.systemd1", path: "/org/freedesktop/systemd1", iface: "org.freedesktop.systemd1.Manager",
            member: "StartUnit", arguments: [new DBus.string("crumpet-emergency.service"), new DBus.string("replace")]
        })
        reply.finished.connect(() => { emergency.failed = reply.isError })
    }
    TextMetrics { id: words; font { family: Look.font; pixelSize: 16 * Look.u; weight: Font.Medium } text: emergency.label; readonly property real implicitWidth: advanceWidth }
}
