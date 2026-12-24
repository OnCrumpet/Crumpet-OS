// The small pictures on keys, drawn here as lines in a square of 24.
import QtQuick
import QtQuick.Shapes

Shape {
    property string name
    property color colour: Look.text
    property bool filled: false
    readonly property var lines: ({
        shift: "M12 4 L4 12 L8 12 L8 19 L16 19 L16 12 L20 12 Z",
        locked: "M12 3 L4 11 L8 11 L8 16 L16 16 L16 11 L20 11 Z M8 20 L16 20",
        "delete": "M8 5 L21 5 L21 19 L8 19 L2 12 Z M11 9 L17 15 M17 9 L11 15",
        enter: "M20 5 L20 13 L5 13 M10 8 L5 13 L10 18",
        go: "M4 12 L20 12 M14 6 L20 12 L14 18",
        done: "M4 13 L9 18 L20 6",
        globe: "M12 3 A9 9 0 1 0 12 21 A9 9 0 1 0 12 3 Z M3 12 L21 12 M12 3 C7 8 7 16 12 21 M12 3 C17 8 17 16 12 21",
        hide: "M5 9 L12 16 L19 9"
    })
    width: 24; height: 24
    preferredRendererType: Shape.CurveRenderer
    ShapePath {
        strokeColor: colour
        strokeWidth: 1.8
        fillColor: filled ? colour : "transparent"
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
        PathSvg { path: lines[name] || "" }
    }
}
