// 작은 그림 단추의 그림 (아이콘 테마를 읽지 않아서 로그인 화면에서도 같음)
import QtQuick
import QtQuick.Shapes

Item {
    id: glyph
    property string name
    property color ink: "#fff"
    readonly property var lines: ({
        go: "M5 12H19M13 6L19 12L13 18",
        eye: "M2 12C5 6.5 8.5 4.5 12 4.5S19 6.5 22 12C19 17.5 15.5 19.5 12 19.5S5 17.5 2 12ZM15 12A3 3 0 1 1 9 12A3 3 0 1 1 15 12",
        "eye-off": "M2 12C5 6.5 8.5 4.5 12 4.5S19 6.5 22 12C19 17.5 15.5 19.5 12 19.5S5 17.5 2 12ZM4 20L20 4",
        moon: "M20 14.5A8.5 8.5 0 1 1 9.5 4A7 7 0 0 0 20 14.5Z",
        off: "M12 3V11M7 6A8 8 0 1 0 17 6",
        previous: "M18 6L9 12L18 18ZM6 6V18",
        next: "M6 6L15 12L6 18ZM18 6V18",
        play: "M7 5L19 12L7 19Z",
        pause: "M8 5V19M16 5V19",
        net: "M3 9.5A13 13 0 0 1 21 9.5M6.5 13.5A8 8 0 0 1 17.5 13.5M10 17.2A3 3 0 0 1 14 17.2",
        battery: "M3 8H18V16H3ZM21 11V13"
    })
    Shape {
        anchors.centerIn: parent
        width: 24; height: 24
        scale: 0.82
        layer { enabled: true; samples: 4; smooth: true }
        ShapePath {
            strokeColor: glyph.ink; strokeWidth: 2; fillColor: "transparent"
            capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
            PathSvg { path: glyph.lines[glyph.name] ?? "" }
        }
    }
}
