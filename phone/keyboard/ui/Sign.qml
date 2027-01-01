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
        hide: "M5 9 L12 16 L19 9",
        emoji: "M12 3 A9 9 0 1 0 12 21 A9 9 0 1 0 12 3 Z M9 9 L9 10.5 M15 9 L15 10.5 M8 14 C10 17 14 17 16 14",
        recent: "M12 3 A9 9 0 1 0 12 21 A9 9 0 1 0 12 3 Z M12 7 L12 12 L15.5 14",
        faces: "M12 3 A9 9 0 1 0 12 21 A9 9 0 1 0 12 3 Z M9 9 L9 10.5 M15 9 L15 10.5 M8 14 C10 17 14 17 16 14",
        nature: "M5 19 C4 9 10 4 20 4 C20 14 15 20 5 19 Z M5 19 L14 10",
        food: "M6 3 L6 9 A3 3 0 0 0 12 9 L12 3 M9 3 L9 21 M17 21 L17 3 C14 5 14 11 17 13",
        places: "M4 16 L4 12 L6.5 6 L17.5 6 L20 12 L20 16 Z M4 12 L20 12 M7 16 L7 19 M17 16 L17 19",
        play: "M12 3 A9 9 0 1 0 12 21 A9 9 0 1 0 12 3 Z M5.5 6 C9 9 9 15 5.5 18 M18.5 6 C15 9 15 15 18.5 18",
        things: "M9 18 L15 18 M10 21 L14 21 M9 18 C9 14 6 13 6 9 A6 6 0 0 1 18 9 C18 13 15 14 15 18",
        marks: "M12 20 C4 14 3 10 4.5 7 C6.5 4 10.5 4.5 12 8 C13.5 4.5 17.5 4 19.5 7 C21 10 20 14 12 20 Z",
        flags: "M5 21 L5 4 C9 2 13 6 19 4 L19 13 C13 15 9 11 5 13"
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
