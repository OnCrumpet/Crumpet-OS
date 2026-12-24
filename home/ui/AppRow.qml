// A row of apps. It stays on the app it was on when the list changes under it.
import QtQuick

FocusScope {
    id: row
    property string title
    property var list: []
    property bool window: false
    property string moving: ""
    readonly property var chosen: list[view.currentIndex] || null
    property string stay: ""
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
        model: row.list
        onModelChanged: {
            const kept = row.stay
            if (kept) row.goTo(kept)
        }
        onCurrentIndexChanged: if (activeFocus || !row.stay) row.stay = row.key(row.list[currentIndex])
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
