// A row of cards that the remote goes through, for the hours and the days.
import QtQuick
import "../ui"

ListView {
    id: strip
    property var list: []
    property real wide
    property real high
    property Component delegateInside
    /// What is read aloud of one.
    property var says: one => []
    signal key(var event)
    height: high
    orientation: ListView.Horizontal
    interactive: false
    keyNavigationEnabled: false
    spacing: 14 * Look.u
    leftMargin: Look.side
    rightMargin: Look.side
    preferredHighlightBegin: Look.side
    preferredHighlightEnd: width - Look.side
    highlightRangeMode: ListView.ApplyRange
    highlightMoveDuration: Look.smooth
    highlightMoveVelocity: -1
    model: list.length
    readonly property var spoken: list[currentIndex] ? says(list[currentIndex]) : []
    /// The chosen one, by its day or its time: at the full hour the first is gone, and where
    /// that makes the row shorter it is made anew.
    property string held
    function choose(index) { currentIndex = index; held = nameOf(list[index]) }
    function nameOf(one) { return one ? one.date || one.time || "" : "" }
    /// One that is gone is forgotten, or tomorrow's of the same name would be chosen later.
    function keep() { if (activeFocus && held && list.length) choose(Math.max(0, list.findIndex(one => nameOf(one) === held))) }
    onListChanged: keep()
    onCountChanged: keep()
    onActiveFocusChanged: if (!activeFocus) { currentIndex = 0; held = "" }
    Keys.onPressed: event => {
        const by = event.key === Qt.Key_Left ? -1 : event.key === Qt.Key_Right ? 1 : 0
        if (!by) { key(event); return }
        event.accepted = true
        choose(Math.max(0, Math.min(count - 1, currentIndex + (place.rightToLeft ? -by : by))))
    }
    delegate: Rectangle {
        id: card
        required property int index
        readonly property bool chosen: ListView.isCurrentItem && strip.activeFocus
        width: strip.wide
        height: strip.high
        radius: Look.corner
        color: chosen ? Look.text : Look.plate
        border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
        Behavior on color { ColorAnimation { duration: Look.quick } }
        Loader {
            id: inside
            anchors.centerIn: parent
            sourceComponent: strip.delegateInside
            Binding { target: inside.item; property: "one"; value: strip.list[card.index] || ({}) }
            Binding { target: inside.item; property: "chosen"; value: card.chosen }
        }
    }
}
