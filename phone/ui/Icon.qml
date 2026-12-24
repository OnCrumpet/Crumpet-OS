// An app: touch it, hold it for more, or hold it and carry it to another place.
import QtQuick
import "../ui"

Item {
    id: icon
    property var app: ({})
    property bool named: true
    property real size: 60 * Look.u
    property bool carries: false
    /// Under a finger that rests on it. The page must not take the finger away then.
    property alias held: finger.heldNow
    signal opened
    signal more
    signal dropped(real x, real y)
    implicitWidth: 84 * Look.u
    implicitHeight: size + (named ? 30 * Look.u : 0)
    z: finger.carrying ? 5 : 0
    Accessible.role: Accessible.Button
    Accessible.name: app.name || ""
    Accessible.onPressAction: opened()

    Item {
        id: whole
        width: parent.width; height: parent.height
        scale: finger.carrying ? 1.15 : finger.pressed ? 0.92 : 1
        Behavior on scale { NumberAnimation { duration: Look.quick } }
        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            width: icon.size; height: width
            sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio), Math.ceil(width * Screen.devicePixelRatio))
            source: Look.icon(icon.app.icon)
        }
        Words {
            visible: icon.named && !finger.carrying
            y: icon.size + 7 * Look.u
            width: parent.width
            leftPadding: 3 * Look.u; rightPadding: leftPadding
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            lineHeight: 0.95
            text: icon.app.name || ""
            font { pixelSize: 12.5 * Look.u; weight: Font.Medium }
        }
    }
    MouseArea {
        id: finger
        property bool carrying: false
        property point from
        anchors.fill: parent
        pressAndHoldInterval: 420
        property bool heldNow: false
        onPressed: mouse => { from = Qt.point(mouse.x, mouse.y); heldNow = false }
        onPressAndHold: { heldNow = true; if (!icon.carries) icon.more() }
        onPositionChanged: mouse => {
            if (!heldNow || !icon.carries) return
            if (!carrying && Math.hypot(mouse.x - from.x, mouse.y - from.y) > 10 * Look.u) carrying = true
            if (carrying) { whole.x = mouse.x - from.x; whole.y = mouse.y - from.y }
        }
        onReleased: mouse => {
            const carried = carrying, held = heldNow
            rest()  // first: once it is dropped elsewhere, this icon is gone
            if (carried) icon.dropped(icon.x + mouse.x, icon.y + mouse.y)
            else if (held && icon.carries) icon.more()
        }
        onCanceled: rest()
        onClicked: icon.opened()
        function rest() { carrying = heldNow = false; whole.x = whole.y = 0 }
    }
}
