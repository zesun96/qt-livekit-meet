import QtQuick
import QtQuick.Shapes

Item {
    id: icon
    property string name: "microphone"
    property color color: "#eef2f6"
    implicitWidth: 24
    implicitHeight: 24
    readonly property var paths: ({
        "microphone": "M9 5a3 3 0 0 1 6 0v7a3 3 0 0 1-6 0z M5 10v2a7 7 0 0 0 14 0v-2 M12 19v3 M8 22h8",
        "microphone-off": "M9 5a3 3 0 0 1 6 0v6 M9 9v3a3 3 0 0 0 5 2 M5 10v2a7 7 0 0 0 12 5 M19 10v2 M12 19v3 M8 22h8 M2 2l20 20",
        "camera": "M3 5h12a1 1 0 0 1 1 1v12a1 1 0 0 1-1 1H3a1 1 0 0 1-1-1V6a1 1 0 0 1 1-1z M16 9l6-4v14l-6-4",
        "camera-off": "M7 5h8a1 1 0 0 1 1 1v6 M16 9l6-4v14l-3-2 M16 16v2a1 1 0 0 1-1 1H3a1 1 0 0 1-1-1V6 M2 2l20 20",
        "screen": "M8 17H3a1 1 0 0 1-1-1V4a1 1 0 0 1 1-1h18a1 1 0 0 1 1 1v12a1 1 0 0 1-1 1h-5 M12 21V9 M8 13l4-4 4 4",
        "window": "M3 3h18a1 1 0 0 1 1 1v16a1 1 0 0 1-1 1H3a1 1 0 0 1-1-1V4a1 1 0 0 1 1-1z M2 8h20 M6 5.5h.1 M10 5.5h.1",
        "stop": "M5 5h14v14H5z",
        "chat": "M4 3h16a2 2 0 0 1 2 2v12a2 2 0 0 1-2 2H9l-6 3v-3a1 1 0 0 1-1-1V5a2 2 0 0 1 2-2z M7 8h10 M7 13h7",
        "leave": "M3 17l-2-4q11-10 22 0l-2 4-5-2v-3q-4-2-8 0v3z",
        "chevron": "M7 14l5-5 5 5"
    })
    Shape {
        width: 24
        height: 24
        transform: Scale { xScale: icon.width / 24; yScale: icon.height / 24 }
        ShapePath {
            strokeColor: icon.color
            strokeWidth: 1.8
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: icon.paths[icon.name] || "" }
        }
    }
}
