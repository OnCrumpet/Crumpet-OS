// The days an alarm rings on.
import QtQuick
import "../ui"

FocusScope {
    id: page
    property var chosen: []
    property var done: null
    property var no: null
    visible: false
    function ask(what) {
        chosen = (what.days || []).map(day => Number(day)); done = what.done; no = what.no
        visible = true
        lines.toFirst()
        lines.forceActiveFocus()
    }
    function finish(list) { visible = false; done(list) }
    function flip(day) { chosen = chosen.includes(day) ? chosen.filter(one => one !== day) : [...chosen, day].sort() }
    readonly property int week: Qt.locale().firstDayOfWeek
    Bell { id: bell }
    Words { id: title; anchors { left: lines.left; top: parent.top; topMargin: 70 * Look.u } width: lines.width; text: qsTr("On which days?"); wrapMode: Text.Wrap; font { pixelSize: 54 * Look.u; weight: Font.Bold } }
    Lines {
        id: lines
        readonly property var spokenTitle: title.text
        anchors { horizontalCenter: parent.horizontalCenter; top: title.bottom; topMargin: 36 * Look.u; bottom: parent.bottom; bottomMargin: 40 * Look.u }
        width: Math.min(1000 * Look.u, parent.width - 2 * Look.side)
        lineHeight: 72 * Look.u
        list: [
            ...(page.chosen.length ? [{ label: qsTr("Save"), about: bell.days(page.chosen), sign: "check", run: () => page.finish(page.chosen) }] : []),
            { label: qsTr("Once"), about: qsTr("The next time it is that late."), sign: "bell", run: () => page.finish([]) },
            { label: qsTr("Every day"), sign: "calendar", run: () => page.finish([1, 2, 3, 4, 5, 6, 7]) },
            { label: bell.days([1, 2, 3, 4, 5]), sign: "calendar", run: () => page.finish([1, 2, 3, 4, 5]) },
            { kind: "head", label: qsTr("Or choose them") },
            // In the order of the country's week, which begins on Sunday or Saturday in many.
            ...[0, 1, 2, 3, 4, 5, 6].map(by => (page.week + 6 + by) % 7 + 1).map(day => ({ kind: "switch", label: bell.name(day), value: page.chosen.includes(day), run: () => page.flip(day) }))
        ]
        onBack: { page.visible = false; page.no() }
    }
}
