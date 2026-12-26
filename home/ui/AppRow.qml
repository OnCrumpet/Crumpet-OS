// A row of apps. It stays on the app it was on when the list changes under it.
import QtQuick

FocusScope {
    id: row
    property string title
    readonly property string spokenTitle: title
    property var list: []
    property bool window: false
    property string moving: ""
    property var says: app => app.about || ""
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
        if (at >= 0) { view.currentIndex = at; row.stay = which }
    }

    /// Where the chosen one is on the screen, and the one that is nearest to such a place.
    function middle() { return view.currentItem ? view.currentItem.x - view.contentX + view.currentItem.width / 2 : 0 }
    function enter(middle) {
        let best = -1, off = Infinity
        for (let i = 0; i < view.count; i++) {
            const one = view.itemAtIndex(i)
            if (!one) continue
            const from = one.x - view.contentX, now = Math.abs(from + one.width / 2 - middle)
            if (from >= Look.side - 1 && from + one.width <= view.width - Look.side + 1 && now < off) { best = i; off = now }
        }
        if (best >= 0) view.currentIndex = best
        row.stay = row.key(row.list[view.currentIndex])
    }
    /// To its first, for a row whose order is always new.
    function rewind() { stay = key(list[0]); view.currentIndex = 0; view.positionViewAtBeginning() }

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
            about: row.says(modelData)
            running: windows.open.length > 0 && windows.windowOf(modelData.id) !== ""
            done: progress.of[modelData.id] ?? -1
            focus: ListView.isCurrentItem
            chosen: ListView.isCurrentItem && row.activeFocus
            moving: row.moving !== "" && row.moving === modelData.id
            onOpened: { view.currentIndex = index; row.opened(modelData) }
            onMore: { view.currentIndex = index; row.more(modelData) }
        }
    }
}
