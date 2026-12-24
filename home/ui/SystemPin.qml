// The TV's side of the PIN before the system is changed, which children need as well.
import QtQuick

PinTalk {
    id: talk
    property var then: null            // run once there is a PIN
    readonly property bool kids: family.children.length > 0 || !!then
    pin: systemPin
    choose: qsTr("Choose a PIN for the system")
    about: kids ? qsTr("At least 4 digits that the children do not know. If you forget it, the device may have to be erased.")
        : qsTr("At least 4 digits. If you forget it, the repair screen can switch it off, which takes an hour.")
    now: qsTr("The PIN of the system as it is now")
    off: qsTr("The PIN of the system, to turn it off")
    function first(next) { then = next || null; set() }
    onLeft: then = null
    // Perhaps because there is one already, chosen elsewhere.
    onFailed: { then = null; if (family.works) family.look() }
    onKept: {
        const next = then
        then = null
        device.readSystem()
        // Whether there is a PIN now is only known from the service.
        if (family.works) family.ask({ do: "status" }, why => { if (why) failed(why); else if (next) next() })
    }
}
