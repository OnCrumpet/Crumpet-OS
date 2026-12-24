// How much, with a finger: 0 to 100. With a sign in it, it is a wide one for the shade.
import QtQuick
import "../ui"

Item {
    id: slide
    property real value: 0
    property string sign: ""
    property bool off: false
    signal moved(int value)
    signal pressedSign
    // Under the finger it shows where the finger is, and not what comes back a moment later.
    readonly property real shown: finger.pressed && finger.moves ? finger.at : value
    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: slide.sign ? parent.height : 6 * Look.u
        radius: Math.min(height / 2, 18 * Look.u)
        color: slide.sign ? "#262d3b" : "#454c5c"
        clip: true
        Rectangle {
            readonly property real least: slide.sign ? 52 * Look.u : 0
            width: least + (parent.width - least) * slide.shown / 100
            height: parent.height
            radius: parent.radius
            color: slide.off ? "#5a6376" : Look.deepAccent
        }
    }
    Rectangle { visible: !slide.sign; width: 18 * Look.u; height: width; radius: width / 2; color: "white"; anchors.verticalCenter: parent.verticalCenter; x: (parent.width - width) * slide.shown / 100 }
    Sign { visible: !!slide.sign; x: 16 * Look.u; anchors.verticalCenter: parent.verticalCenter; name: slide.sign; size: 22 * Look.u; colour: "white" }
    MouseArea {
        id: finger
        anchors { fill: parent; margins: slide.sign ? 0 : -10 * Look.u }
        property real at: 0
        property bool moves: false
        property real from
        preventStealing: moves
        function read(x) {
            const least = slide.sign ? 52 * Look.u : 0
            at = Math.max(0, Math.min(100, (x + (slide.sign ? 0 : -10 * Look.u) - least) / (slide.width - least) * 100))
            slide.moved(Math.round(at))
        }
        onPressed: mouse => { from = mouse.x; moves = false }
        onPositionChanged: mouse => { if (Math.abs(mouse.x - from) > 5 * Look.u) moves = true; if (moves) read(mouse.x) }
        onClicked: mouse => { if (moves) return; if (slide.sign && mouse.x < 52 * Look.u) slide.pressedSign(); else read(mouse.x) }
    }
}
