// All channels, to choose favourites and put away what nobody here watches.
import QtQuick
import "../ui"

FocusScope {
    id: page
    signal leave
    signal watch(string id)
    signal ask(var what)
    signal find
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property var lines: {
        live.news
        return [
            ...live.everyChannel.map(one => ({
                label: (one.number ? one.number + "  " : "") + one.name,
                about: one.away ? qsTr("Put away") : (live.nowAndNext(one.id)[0] || {}).title || "",
                sign: one.favourite ? "heart" : one.away ? "minus" : "screen",
                run: () => page.choose(one)
            })),
            { label: qsTr("Find channels"), about: qsTr("After you moved the aerial, or when a channel is missing"), sign: "aerial", kind: "go", run: () => page.find() },
            ...(live.encrypted ? [{ kind: "says", label: qsTr("Encrypted channels, which cannot be shown: %1").arg(live.encrypted) }] : [])
        ]
    }
    function open() { list.stay = Math.max(0, live.everyChannel.findIndex(one => one.id === (live.channels[live.at] || {}).id)); list.currentIndex = list.stay; list.positionViewAtIndex(list.stay, ListView.Center) }
    function choose(one) {
        ask({ title: one.name, choices: [
            ...(one.away ? [] : [{ label: qsTr("Watch"), sign: "begin", run: () => page.watch(one.id) },
                { label: one.favourite ? qsTr("No longer a favourite") : qsTr("Favourite"), about: one.favourite ? "" : qsTr("Comes first in the guide"), sign: "heart", run: () => live.setFavourite(one.id, !one.favourite) }]),
            { label: one.away ? qsTr("Show again") : qsTr("Put away"), about: one.away ? "" : qsTr("It is left out of the guide and when you change channels."), sign: one.away ? "plus" : "minus", run: () => live.setAway(one.id, !one.away) }
        ] })
    }
    Words { x: device.rightToLeft ? parent.width - width - Look.side : Look.side; y: 70 * Look.u; text: qsTr("Channels"); font { pixelSize: 64 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
    Lines {
        id: list
        focus: true
        anchors { left: parent.left; leftMargin: Look.side; top: parent.top; topMargin: 190 * Look.u; bottom: parent.bottom; bottomMargin: 60 * Look.u }
        width: parent.width - 2 * Look.side - 540 * Look.u
        list: page.lines
        onBack: page.leave()
    }
}
