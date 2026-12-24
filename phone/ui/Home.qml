// The first page: the time, the apps that were put here, and the four that are always at hand.
import QtQuick
import "../ui"

Item {
    id: page
    signal opened(var app, Item item)
    signal more(var app, string group)
    signal search
    signal down
    signal pulled(real way)            // a finger goes up over the page, to all apps
    signal released(real way, real speed)

    readonly property int across: width > height ? 7 : 4
    readonly property var dock: apps.home.slice(0, across)
    readonly property var rest: apps.home.slice(across)
    readonly property real cell: (width - 32 * Look.u) / across

    property bool fromField: false
    property bool holding: false       // an icon is held, so the finger moves that and not the page
    DragHandler {
        enabled: !page.holding
        target: null
        xAxis.enabled: false
        property bool goesDown: false
        onActiveChanged: {
            if (active) { goesDown = activeTranslation.y > 0; return }
            if (!goesDown) page.released(-lastWay, -centroid.velocity.y)
            else if (lastWay > 40 * Look.u) page.down()
        }
        property real lastWay: 0
        onActiveTranslationChanged: if (active) { lastWay = activeTranslation.y; if (!goesDown) page.pulled(-lastWay) }
    }
    Column {
        visible: page.height > page.width
        anchors.horizontalCenter: parent.horizontalCenter
        y: 54 * Look.u
        spacing: 2 * Look.u
        Words { anchors.horizontalCenter: parent.horizontalCenter; text: device.time; font { pixelSize: 76 * Look.u; weight: Font.Light; letterSpacing: -2 * Look.u; features: { "tnum": 1 } } }
        Words { anchors.horizontalCenter: parent.horizontalCenter; text: device.date; color: Look.dim; font { pixelSize: 17 * Look.u; weight: Font.Medium } }
    }

    // From the bottom up, where a thumb is.
    Flickable {
        id: field
        z: page.holding && page.fromField ? 1 : 0
        anchors { left: parent.left; right: parent.right; margins: 16 * Look.u; bottom: find.top; bottomMargin: 14 * Look.u }
        height: Math.min(contentHeight, parent.height - (page.height > page.width ? 220 : 110) * Look.u - (parent.height - find.y))
        contentHeight: grid.height
        interactive: contentHeight > height && !page.holding
        clip: contentHeight > height
        Item {
            id: grid
            width: parent.width
            height: Math.ceil(page.rest.length / page.across) * 104 * Look.u
            Repeater {
                model: page.rest
                Icon {
                    required property var modelData
                    required property int index
                    app: modelData
                    carries: true
                    onHeldChanged: { page.fromField = true; page.holding = held }
                    width: page.cell
                    x: page.placed(index % page.across, page.across) * page.cell
                    y: Math.floor(index / page.across) * 104 * Look.u
                    onOpened: page.opened(app, this)
                    onMore: page.more(app, "home")
                    onDropped: (x, y) => page.put(app, grid.mapToItem(page, x, y))
                }
            }
        }
    }
    Rectangle {
        id: find
        anchors { left: parent.left; right: parent.right; margins: 20 * Look.u; bottom: shelf.top; bottomMargin: 14 * Look.u }
        height: 46 * Look.u
        radius: height / 2
        color: "#14ffffff"
        border { width: 1; color: "#14ffffff" }
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Search apps")
        Row {
            anchors { verticalCenter: parent.verticalCenter; left: parent.left; leftMargin: 18 * Look.u }
            spacing: 12 * Look.u
            Sign { anchors.verticalCenter: parent.verticalCenter; name: "search"; size: 20 * Look.u; colour: Look.dim }
            Words { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Search apps"); color: Look.dim; font.pixelSize: 15 * Look.u }
        }
        TapHandler { onTapped: page.search() }
    }
    Item {
        id: shelf
        anchors { left: parent.left; right: parent.right; margins: 16 * Look.u; bottom: parent.bottom; bottomMargin: 8 * Look.u }
        height: 66 * Look.u
        Repeater {
            model: page.dock
            Icon {
                required property var modelData
                required property int index
                app: modelData
                carries: true
                onHeldChanged: { page.fromField = false; page.holding = held }
                named: false
                width: shelf.width / page.across
                x: (page.placed(index, page.dock.length) + (page.across - page.dock.length) / 2) * width
                onOpened: page.opened(app, this)
                onMore: page.more(app, "home")
                onDropped: (x, y) => page.put(app, shelf.mapToItem(page, x, y))
            }
        }
    }
    /// Where the one with this number stands in a row: the first is on the right in Arabic.
    function placed(index, of) { return place.rightToLeft ? of - 1 - index : index }
    /// The app was carried to this place on the page.
    function put(app, at) {
        const from = apps.home.findIndex(a => a.id === app.id)
        const column = placed(Math.max(0, Math.min(across - 1, Math.floor((at.x - 16 * Look.u) / cell))), across)
        let to = column
        if (at.y < find.y) to = across + Math.max(0, Math.floor((at.y - field.y + field.contentY) / (104 * Look.u))) * across + column
        to = Math.max(0, Math.min(apps.home.length - 1, to))
        if (to !== from) apps.move(app.id, to - from)
    }
}
