// 잠금 화면의 시계와 위젯. 잠금 화면(LockScreenUi.qml)과 설정의 미리보기(lock-preview.qml)가 함께 씀.
// 값이 없거나 이상하면 처음 모양을 씀: 잘못된 설정 때문에 잠금 화면이 망가지면 안 됨
import QtQuick
import QtQuick.Effects

Item {
    id: face
    property string text: ""                         // 설정 값(JSON)
    property bool resting: true                      // 보이는 상태
    property bool ready: true                        // 처음 들어오는 동작을 시작했는지
    property bool gone: false                        // 암호 칸이 나와서 위로 비켜난 상태
    property real unit: 1
    property bool still: false                       // 애니메이션 없이
    readonly property var options: read(text)
    readonly property bool software: GraphicsInfo.api === GraphicsInfo.Software
    property date now: new Date()

    readonly property var parts: ({ calendar: "SonogonCalendar.qml", system: "SonogonSystem.qml", music: "SonogonMusic.qml", note: "SonogonNote.qml", dday: "SonogonDday.qml" })

    function read(text) {
        const first = { style: "wide", place: "left-top", size: 1, color: "#FF5B2E", h24: false, date: true, widgets: ["calendar", "system", "music"], side: "right", note: "", ddayName: "", ddayDate: "", dim: 0, blur: false };
        let got = {};
        try { got = JSON.parse(text) || {}; } catch (e) { }
        const good = {
            style: v => ["wide", "stack", "thin", "analog", "none"].includes(v), place: v => ["left-top", "top", "center", "left-bottom"].includes(v),
            size: v => v >= 0.5 && v <= 1.6, color: v => /^#[0-9a-fA-F]{6}$/.test(v), h24: v => typeof v === "boolean", date: v => typeof v === "boolean",
            widgets: v => Array.isArray(v), side: v => v === "left" || v === "right", note: v => typeof v === "string", ddayName: v => typeof v === "string", ddayDate: v => typeof v === "string",
            dim: v => v >= 0 && v <= 0.8, blur: v => typeof v === "boolean" };
        for (const k in first) if (k in got && good[k](got[k])) first[k] = got[k];
        first.widgets = first.widgets.filter((w, i, all) => face.parts[w] && all.indexOf(w) === i);
        return first;
    }
    function ms(n) { return still ? 0 : n; }

    Timer { interval: 1000; running: true; repeat: true; onTriggered: face.now = new Date() }

    readonly property real edge: Math.round(44 * unit)
    readonly property bool mirror: options.side === "left" && options.place.startsWith("left") && options.widgets.length > 0        // 위젯과 같은 쪽이면 시계가 반대쪽으로
    readonly property bool centered: !options.place.startsWith("left")
    readonly property string hour: options.h24 ? String(now.getHours()).padStart(2, "0") : String(now.getHours() % 12 || 12)
    readonly property string minute: String(now.getMinutes()).padStart(2, "0")

    // ---------------------------------------------------------------- 시계

    Item {
        id: clock
        visible: face.options.style !== "none"
        width: body.width
        height: body.height
        readonly property real home: face.centered ? (face.width - width) / 2 : face.mirror ? face.width - width - face.edge : face.edge
        x: home - (face.ready || face.centered ? 0 : 90 * face.unit * (face.mirror ? -1 : 1))
        y: (face.options.place === "center" ? (face.height - height) / 2 : face.options.place === "left-bottom" ? face.height - height - face.edge : face.options.style === "analog" ? face.edge : face.edge * 0.7) - (face.gone ? 90 * face.unit : 0)
        opacity: face.resting ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: face.ms(face.resting ? 500 : 200) } }
        Behavior on x { enabled: !face.still; NumberAnimation { duration: 800; easing.type: Easing.OutCubic } }
        Behavior on y { enabled: !face.still; NumberAnimation { duration: 380; easing.type: Easing.OutCubic } }
        layer.enabled: !face.software                // 밝은 배경에서도 흰 글자가 읽히게 옅은 그림자
        layer.effect: MultiEffect { shadowEnabled: true; shadowColor: "#000"; shadowOpacity: 0.45; shadowBlur: 0.7; shadowVerticalOffset: 2; autoPaddingEnabled: true }

        Column {
            id: body
            readonly property real big: Math.round((face.options.style === "stack" ? 190 : 150) * face.unit * face.options.size)
            readonly property int side: face.centered ? Text.AlignHCenter : face.mirror ? Text.AlignRight : Text.AlignLeft
            function place(w) { return side === Text.AlignHCenter ? (width - w) / 2 : side === Text.AlignRight ? width - w : 0; }
            spacing: face.options.style === "analog" ? 18 * face.unit : face.options.style === "stack" ? 14 * face.unit : 0

            Row {
                visible: face.options.style === "wide" || face.options.style === "thin"
                x: body.place(width)
                spacing: body.big * (face.options.style === "thin" ? 0.02 : 0.14)
                Text {
                    id: hours
                    text: face.hour + (face.options.style === "thin" ? ":" : "")
                    color: "#fff"
                    font.pixelSize: body.big
                    font.weight: face.options.style === "thin" ? Font.Light : Font.Bold
                    font.letterSpacing: -3 * face.unit
                    lineHeight: 0.8
                }
                Text { text: face.minute; color: face.options.color; font: hours.font; lineHeight: 0.8 }
            }
            Column {
                visible: face.options.style === "stack"
                x: body.place(width)
                Repeater {
                    model: 2
                    Text {
                        required property int index
                        x: (parent.width - width) * (body.side === Text.AlignRight ? 1 : body.side === Text.AlignHCenter ? 0.5 : 0)
                        height: body.big * 0.92
                        verticalAlignment: Text.AlignVCenter
                        text: index ? face.minute : face.hour.padStart(2, "0")
                        color: index ? face.options.color : "#fff"
                        font.pixelSize: body.big
                        font.weight: Font.Black
                        font.letterSpacing: -5 * face.unit
                    }
                }
            }
            Rectangle {
                id: dial
                visible: face.options.style === "analog"
                x: body.place(width)
                width: Math.round(300 * face.unit * face.options.size)
                height: width
                radius: width / 2
                color: "#b31a1a1a"
                border { width: Math.max(1, 2 * face.unit); color: "#40ffffff" }
                Repeater {
                    model: 12
                    Item {
                        required property int index
                        anchors.fill: parent
                        rotation: index * 30
                        Rectangle { anchors.horizontalCenter: parent.horizontalCenter; y: dial.width * 0.055; width: Math.max(2, dial.width * (parent.index % 3 ? 0.008 : 0.014)); height: dial.width * (parent.index % 3 ? 0.035 : 0.07); radius: width / 2; color: parent.index % 3 ? "#80ffffff" : "#fff" }
                    }
                }
                component Hand: Item {
                    property real long_
                    property real wide
                    property color ink
                    anchors.fill: parent
                    Rectangle { anchors.horizontalCenter: parent.horizontalCenter; y: dial.width * (0.5 - parent.long_); width: dial.width * parent.wide; height: dial.width * (parent.long_ + 0.05); radius: width / 2; color: parent.ink; antialiasing: true }
                }
                Hand { long_: 0.24; wide: 0.03; ink: "#fff"; rotation: (face.now.getHours() % 12) * 30 + face.now.getMinutes() / 2 }
                Hand { long_: 0.36; wide: 0.022; ink: face.options.color; rotation: face.now.getMinutes() * 6 + face.now.getSeconds() / 10 }
                Hand { long_: 0.39; wide: 0.006; ink: "#ccffffff"; rotation: face.now.getSeconds() * 6 }
                Rectangle { anchors.centerIn: parent; width: dial.width * 0.05; height: width; radius: width / 2; color: "#fff" }
            }
            Text {
                visible: face.options.date
                x: body.place(width)
                text: face.now.toLocaleDateString(Qt.locale("ko_KR"), "M월 d일 dddd")
                color: "#fff"
                font.pixelSize: Math.round(30 * face.unit * Math.min(1.15, face.options.size))
                font.weight: Font.Medium
            }
        }
    }

    // ---------------------------------------------------------------- 위젯. 하나를 읽지 못해도 나머지는 그대로 나옴

    Column {
        id: tiles
        readonly property bool west: face.options.side === "left"
        x: west ? face.edge : face.width - width - face.edge
        y: face.edge
        width: Math.round(Math.max(270, Math.min(360, face.width * 0.24)))
        spacing: 12
        transformOrigin: west ? Item.TopLeft : Item.TopRight
        scale: Math.min(1, (face.height - 2 * face.edge) / Math.max(1, implicitHeight))            // 많이 골라도 화면 밖으로 나가지 않게
        Repeater {
            model: face.options.widgets
            Rectangle {
                id: tile
                required property string modelData
                required property int index
                opacity: face.resting ? 1 : 0
                transform: Translate {
                    x: face.resting ? 0 : 120 * face.unit * (tiles.west ? -1 : 1)
                    Behavior on x { enabled: !face.still; SequentialAnimation { PauseAnimation { duration: tile.index * 90 } NumberAnimation { duration: face.resting ? 700 : 300; easing.type: Easing.OutCubic } } }
                }
                Behavior on opacity { enabled: !face.still; SequentialAnimation { PauseAnimation { duration: tile.index * 90 } NumberAnimation { duration: face.resting ? 500 : 180 } } }
                width: tiles.width
                height: content.item ? content.item.implicitHeight + 32 : 0
                visible: content.status === Loader.Ready && content.item.shown
                radius: 16
                color: "#d91a1a1a"
                Loader {
                    id: content
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }          // 높이는 내용이 정함
                    source: face.parts[tile.modelData]
                    onLoaded: if ("options" in item) item.options = Qt.binding(() => face.options)
                }
            }
        }
    }
}
