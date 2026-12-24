// What is left of an hour, as a disc that gets smaller: it needs no reading. More than an hour
// is a whole disc.
import QtQuick
import QtQuick.Shapes

Item {
    id: disc
    property var seconds: null
    readonly property real part: seconds === null ? 1 : Math.max(0, Math.min(1, seconds / 3600))
    readonly property bool soon: seconds !== null && seconds <= 600
    implicitWidth: 84 * Look.u
    implicitHeight: width
    Rectangle { anchors.fill: parent; radius: width / 2; color: "#24ffffff" }
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: -1
            fillColor: disc.soon ? Look.bad : Look.accent
            startX: disc.width / 2; startY: disc.height / 2
            PathAngleArc {
                moveToStart: false
                centerX: disc.width / 2; centerY: disc.height / 2
                radiusX: disc.width / 2 - 6 * Look.u; radiusY: radiusX
                startAngle: -90; sweepAngle: 360 * disc.part
            }
        }
    }
}
