// The Wi-Fi networks in reach, and joining one. A network joined here is known to Plasma's own Wi-Fi
// page too, and the other way round.
import QtQuick
import org.kde.plasma.networkmanagement as Net

Item {
    id: networks
    property var found: []
    property string joined: ""
    property bool cable: false
    readonly property bool wifi: devices.wirelessDeviceAvailable
    property string joining: ""
    signal success
    signal failure

    Net.AvailableDevices { id: devices }
    Net.Handler { id: handler }
    Instantiator {
        id: all
        model: Net.NetworkModel {}
        delegate: QtObject { readonly property var its: model }
    }

    function look() {
        const best = {}
        let on = "", wired = false
        for (let i = 0; i < all.count; i++) {
            const n = all.objectAt(i)?.its
            if (!n) continue
            const active = n.ConnectionState === Net.Enums.Activated
            if (n.Type === Net.Enums.Wired && active) wired = true
            if (n.Type !== Net.Enums.Wireless || !n.Ssid) continue
            if (active) on = n.Ssid
            if (best[n.Ssid] && !n.Uuid && best[n.Ssid].signal >= n.Signal) continue
            best[n.Ssid] = {
                name: n.Ssid, signal: n.Signal, security: n.SecurityType,
                known: !!n.Uuid, device: n.DevicePath
            }
        }
        cable = wired
        joined = on
        found = Object.values(best).filter(n => n.device).sort((a, b) =>
            (b.name === on) - (a.name === on) || b.signal - a.signal || a.name.localeCompare(b.name))
    }

    function open(network) { return network.security === Net.Enums.NoneSecurity || network.security === Net.Enums.OWE }
    function needsName(network) {
        return [Net.Enums.WpaEap, Net.Enums.Wpa2Eap, Net.Enums.DynamicWep, Net.Enums.Leap, Net.Enums.Wpa3SuiteB192].includes(network.security)
    }
    function join(network, password) {
        joining = network.name
        shell.run("printf '%s\\n' " + shell.quoted(password) + " | /usr/lib/crumpet-os/join-wifi " + shell.quoted(network.name), code => {
            look()
            joining = ""
            code === 0 ? success() : failure()
        })
    }

    Run { id: shell }
    Timer { interval: 1000; running: true; repeat: true; triggeredOnStart: true; onTriggered: networks.look() }
    Timer { interval: 15000; running: networks.visible && !networks.joining; repeat: true; triggeredOnStart: true; onTriggered: handler.requestScan() }
}
