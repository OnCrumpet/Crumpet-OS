// One app: a picture of its window where it is open and has one, else its icon on its colour.
import QtQuick

FocusScope {
    id: tile
    property var app: ({})
    property bool chosen: false        // the remote is on it
    property bool running: false
    property bool moving: false
    property string about: app.about || ""
    property bool window: false        // a card of an open window
    property int done: -1              // percent of a download it has under way
    // As it was when the remote came. Every new one would be read aloud, over everything else.
    property int doneThen: -1
    onChosenChanged: if (chosen) doneThen = done
    onDoneChanged: if (done < 0) doneThen = -1
    signal opened
    signal more
    width: (window ? 400 : 320) * Look.u
    height: (window ? 225 : 180) * Look.u
    z: chosen ? 1 : 0

    Press { id: press; holds: true; onPressed: { Look.click("ok"); tile.opened() } onHeld: { Look.click("ok"); tile.more() } }
    Keys.onPressed: event => press.keyDown(event)
    Keys.onReleased: event => press.keyUp(event)
    onActiveFocusChanged: if (!activeFocus) press.letGo()
    Accessible.role: Accessible.Button
    Accessible.name: app.name || ""
    Accessible.focused: chosen
    readonly property var spoken: [app.name, running && !window ? qsTr("Open now") : "", doneThen >= 0 ? doneThen + "%" : "", window && app.title !== app.name ? app.title : "", about, app.offered ? qsTr("see it in Crumpet Market") : ""]

    Item {
        anchors.fill: parent
        scale: tile.chosen ? (press.down ? 1.03 : 1.09) : 1
        Behavior on scale { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }

        // The ring stands off the tile, so it is seen on any colour.
        Rectangle {
            anchors { fill: parent; margins: -7 * Look.u }
            radius: Look.corner + 7 * Look.u
            color: "transparent"
            border { width: 4 * Look.u; color: tile.moving ? Look.accent : Look.text }
            opacity: tile.chosen ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Look.quick } }
        }
        Rectangle {
            anchors.fill: parent
            radius: Look.corner
            visible: !shot.visible
            readonly property color base: tile.app.colour || Look.surface
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.lighter(tileBase.base, 1.35) }
                GradientStop { position: 1; color: tileBase.base }
            }
            id: tileBase
            Sign { visible: !!tile.app.sign; anchors.centerIn: parent; name: tile.app.sign || ""; size: 84 * Look.u }
            // Until its icon is there, and for one that has none.
            Words {
                id: letter
                visible: !tile.app.sign && icon.status !== Image.Ready
                anchors.centerIn: parent
                text: String.fromCodePoint((tile.app.name || " ").codePointAt(0)).toUpperCase()
                opacity: 0.8
                font { pixelSize: 84 * Look.u; weight: Font.DemiBold }
            }
            Image {
                id: icon
                visible: !tile.app.sign
                anchors.centerIn: parent
                width: 96 * Look.u
                height: width
                sourceSize: Qt.size(Math.ceil(width * 1.1), Math.ceil(width * 1.1))
                source: tile.app.sign ? "" : Look.icon(tile.app.icon)
                asynchronous: true
            }
        }
        Image {
            id: shot
            anchors.fill: parent
            source: tile.window && tile.app.picture || ""
            visible: status === Image.Ready
            Image {
                anchors { left: parent.left; bottom: parent.bottom; margins: 14 * Look.u }
                width: 52 * Look.u
                height: width
                sourceSize: Qt.size(Math.ceil(width), Math.ceil(width))
                source: Look.icon(tile.app.icon)
            }
        }
        // How far its download is. The picture above can be from long ago.
        Rectangle {
            visible: tile.done >= 0
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12 * Look.u; leftMargin: (shot.visible ? 80 : 12) * Look.u }
            height: 48 * Look.u
            radius: 12 * Look.u
            color: "#e6101420"
            border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
            Rectangle {
                anchors { left: parent.left; right: far.left; margins: 14 * Look.u; verticalCenter: parent.verticalCenter }
                height: 10 * Look.u
                radius: height / 2
                color: "#454c5c"
                Rectangle { width: Math.max(height, parent.width * tile.done / 100); height: parent.height; radius: height / 2; color: Look.accent }
            }
            Words {
                id: far
                anchors { right: parent.right; rightMargin: 14 * Look.u; verticalCenter: parent.verticalCenter }
                text: tile.done + "%"
                font { pixelSize: 26 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } }
            }
        }
        // Only an offer: it is not on this device.
        Sign {
            visible: !!tile.app.offered
            anchors { right: parent.right; top: parent.top; margins: 14 * Look.u }
            name: "market"
            size: 34 * Look.u
            opacity: 0.8
        }
        // It is open, and pressing it goes back to where one was.
        Rectangle {
            visible: tile.running && !tile.window
            anchors { right: parent.right; top: parent.top; margins: 16 * Look.u }
            width: 14 * Look.u
            height: width
            radius: width / 2
            color: Look.accent
            border { width: 2 * Look.u; color: Look.onLight }
        }
        Row {
            visible: tile.moving
            anchors.centerIn: parent
            spacing: parent.width - 100 * Look.u
            Sign { name: "left"; size: 40 * Look.u }
            Sign { name: "right"; size: 40 * Look.u }
        }
    }
    Words {
        anchors { top: parent.bottom; topMargin: 20 * Look.u; horizontalCenter: parent.horizontalCenter }
        width: Math.min(implicitWidth, parent.width)
        text: tile.app.name || ""
        wrapMode: Text.Wrap
        maximumLineCount: 2
        horizontalAlignment: Text.AlignHCenter
        font { pixelSize: 29 * Look.u; weight: tile.chosen ? Font.DemiBold : Font.Normal }
        color: tile.chosen ? Look.text : Look.dim
    }
    TapHandler { onTapped: { tile.forceActiveFocus(); tile.opened() } onLongPressed: tile.more() }
}
