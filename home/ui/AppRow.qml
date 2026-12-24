// A row of apps. It stays on the app it was on when the list changes under it.
import QtQuick

FocusScope {
    id: row
    property string title
    readonly property string spokenTitle: title
    property var list: []
    property bool window: false
    property string moving: ""
    readonly property var chosen: list[view.currentIndex] || null
    property string stay: ""
    /// The row gives a little and comes back: there is nothing further that way.
    function bump(right) { Look.click("edge"); if (!device.calm) { give.way = right ? -1 : 1; give.restart() } }
    onListChanged: view.fill()
    signal opened(var app)
    signal more(var app)
    readonly property real head: title ? 58 * Look.u : 0
    width: parent ? parent.width : 0
    height: head + (window ? 225 : 180) * Look.u + 92 * Look.u

    function key(app) { return app ? (app.window || app.id) : "" }
    function goTo(which) {
        const at = list.findIndex(app => key(app) === which)
        if (at >= 0) view.currentIndex = at
    }

    Words {
        text: row.title
        anchors { left: parent.left; leftMargin: Look.side }
        font { pixelSize: 30 * Look.u; weight: Font.DemiBold }
        color: row.activeFocus ? Look.text : Look.dim
    }
    ListView {
        id: view
        focus: true
        transform: Translate { id: given }
        SequentialAnimation {
            id: give
            property int way: 1
            NumberAnimation { target: given; property: "x"; to: 16 * Look.u * give.way; duration: 70; easing.type: Easing.OutQuad }
            NumberAnimation { target: given; property: "x"; to: 0; duration: 160; easing.type: Easing.OutBack }
        }
        property bool filling: false
        y: row.head
        width: parent.width
        height: parent.height - row.head
        orientation: ListView.Horizontal
        spacing: 32 * Look.u
        // Not clipped at the sides, and the first and last keep their distance from the edge.
        leftMargin: Look.side
        rightMargin: Look.side
        preferredHighlightBegin: Look.side
        preferredHighlightEnd: width - Look.side
        highlightRangeMode: ListView.ApplyRange
        highlightMoveDuration: Look.smooth
        highlightMoveVelocity: -1
        keyNavigationEnabled: !row.moving
        cacheBuffer: 2000
        Component.onCompleted: fill()
        // A new model puts a list at its start, so where it was is kept over that.
        function fill() {
            const kept = row.stay, was = currentIndex
            filling = true
            model = row.list
            if (!kept) { filling = false; return }
            row.goTo(kept)
            if (row.key(row.list[currentIndex]) !== kept) currentIndex = Math.max(0, Math.min(was, count - 1))
            row.stay = row.key(row.list[currentIndex])
            filling = false
        }
        onCurrentIndexChanged: {
            if (activeFocus && !filling) Look.click("move")
            if (activeFocus || !row.stay) row.stay = row.key(row.list[currentIndex])
        }
        delegate: Tile {
            required property var modelData
            required property int index
            app: modelData
            window: row.window
            running: windows.open.length > 0 && windows.windowOf(modelData.id) !== ""
            focus: ListView.isCurrentItem
            chosen: ListView.isCurrentItem && row.activeFocus
            moving: row.moving !== "" && row.moving === modelData.id
            onOpened: { view.currentIndex = index; row.opened(modelData) }
            onMore: { view.currentIndex = index; row.more(modelData) }
        }
    }
}
