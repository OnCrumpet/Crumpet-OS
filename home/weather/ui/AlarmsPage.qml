// The alarms there are, and a new one. OK on one says what can be done with it.
import QtQuick
import "../ui"

FocusScope {
    id: page
    signal leave
    signal time(var what)
    signal days(var what)
    signal ask(var what)
    function enter() { lines.forceActiveFocus() }
    Bell { id: bell }

    function add() {
        time({ title: qsTr("When should it ring?"), minutes: 7 * 60, goesOn: true, no: () => enter(),
            done: minutes => days({ days: [], no: () => enter(), done: list => { bells.wake({ minutes: minutes, days: list, on: true }); enter() } }) })
    }
    function options(alarm) {
        const change = what => bells.wake(Object.assign({}, alarm, what))
        ask({ title: bells.written(alarm.minutes), text: bell.days(alarm.days), choices: [
            { label: alarm.on ? qsTr("Switch it off") : qsTr("Switch it on"), sign: "bell", run: () => change({ on: !alarm.on }) },
            { label: qsTr("Another time"), sign: "clock", run: () => time({ title: qsTr("When should it ring?"), minutes: alarm.minutes, no: () => enter(), done: minutes => { change({ minutes: minutes, on: true }); enter() } }) },
            { label: qsTr("Other days"), sign: "calendar", run: () => days({ days: alarm.days, no: () => enter(), done: list => { change({ days: list, on: true }); enter() } }) },
            { label: qsTr("Remove it"), sign: "delete", run: () => bells.remove(alarm.id) }] })
    }
    function told(one) {
        const what = one.kind === "timer" ? qsTr("Timer for %1").arg(bell.lasts(one.seconds)) : qsTr("Alarm for %1").arg(bells.written(one.minutes))
        return { kind: "says", label: what, about: one.rang ? qsTr("It rang for ten minutes, and nobody ended it.") : qsTr("It did not ring, as this device was off or asleep."), sign: "warning", tint: Look.accent }
    }
    Lines {
        id: lines
        focus: true
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; bottom: parent.bottom; bottomMargin: 40 * Look.u }
        width: Math.min(1200 * Look.u, parent.width - 2 * Look.side)
        list: [
            ...bells.missed.map(page.told),
            ...(bells.missed.length ? [{ label: qsTr("All right"), sign: "check", run: () => bells.told() }] : []),
            ...bells.alarms.map(alarm => ({ label: bells.written(alarm.minutes), about: bell.days(alarm.days), sign: "bell", kind: "switch", value: alarm.on, run: () => page.options(alarm) })),
            { label: qsTr("New alarm"), sign: "plus", run: () => page.add() },
            { kind: "says", label: "", about: qsTr("It rings over whatever is open, also when this app is closed. Only a device that sleeps or is off stays silent, and so does a TV that is off.") }
        ]
        onBack: page.leave()
        Keys.priority: Keys.BeforeItem
        Keys.onUpPressed: event => { if (currentIndex <= list.findIndex(stops)) page.leave(); else event.accepted = false }
    }
}
