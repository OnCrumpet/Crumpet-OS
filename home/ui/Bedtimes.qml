// What the sleep timer offers, for the quick menu.
pragma Singleton
import QtQuick

QtObject {
    readonly property var minutes: [15, 30, 45, 60, 90, 120]
    /// Its line where the device is turned off, or none: it opens the quick menu, which a child whose time is over
    /// does not get, nor who has not said yet who is watching.
    function offer(timer, shut, run) {
        return shut ? [] : [{ kind: "go", label: qsTr("Sleep timer"), sign: "timer", says: timer.chosen ? qsTr("%1 min").arg(timer.left) : "", run: run }]
    }
    /// `timer` is the sleep timer, `rings` says whether an alarm is set; `choose` gets the minutes, or 0 to switch it off.
    function lines(timer, rings, choose) {
        const lines = [{ kind: "head", label: qsTr("Turn the TV off in") }]
        for (const one of minutes) lines.push({ kind: "choice", label: qsTr("%1 minutes").arg(one), value: timer.chosen === one, says: timer.chosen === one ? qsTr("%1 min left").arg(timer.left) : "", run: () => choose(one) })
        if (timer.chosen) lines.push({ label: qsTr("Leave it on"), sign: "close", run: () => choose(0) })
        lines.push({ kind: "says", label: qsTr("What plays is paused, and you are asked a minute before.") })
        if (rings) lines.push({ kind: "says", sign: "bell", label: qsTr("An alarm does not ring while this device is off or asleep.") })
        return lines
    }
}
