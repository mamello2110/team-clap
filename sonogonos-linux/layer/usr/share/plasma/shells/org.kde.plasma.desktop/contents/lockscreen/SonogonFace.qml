// 잠금 화면의 시계와 위젯. 잠금 화면(LockScreenUi.qml)과 설정의 미리보기(lock-preview.qml)가 함께 씀.
// 값이 없거나 이상하면 처음 모양을 씀: 잘못된 설정 때문에 잠금 화면이 망가지면 안 됨
import QtQuick
import QtQuick.Effects
import org.kde.kirigami as Kirigami

Item {
    id: face
    property string text: ""                         // 설정 값(JSON)
    property bool resting: true                      // 보이는 상태
    property real unit: 1
    property bool still: false                       // 애니메이션 없이
    property bool editing: false                     // 설정의 미리보기: 끌어서 옮길 수 있음
    signal placed(string what, real across, real down)          // 끌어다 놓은 자리(0~1)
    readonly property var options: read(text)
    // 상자 색은 화면 색(밝은 모드, 어두운 모드)을 따라감. 암호 칸도 같은 색을 씀
    SystemPalette { id: palette }
    readonly property bool light: palette.window.hslLightness > 0.5
    readonly property var tone: light ? { point: String(point), box: "#ebffffff", ink: "#1a1a1a", soft: "#5c5c5c", accent: options.accent ? String(Qt.darker(options.accent, 1.2)) : "#C23A10", track: "#d8d8d8", line: "#33000000" }
                                      : { point: String(point), box: "#d91a1a1a", ink: "#ffffff", soft: "#b4b4b4", accent: options.accent ? String(Qt.hsla(Math.max(0, Qt.color(options.accent).hslHue), Qt.color(options.accent).hslSaturation, 0.74, 1)) : "#FF8A68", track: "#3a3a3a", line: "#40ffffff" }
    readonly property color point: options.accent ? Qt.lighter(options.accent, 1.1) : "#FF5B2E"          // 꾸미기에서 고른 색
    readonly property bool software: GraphicsInfo.api === GraphicsInfo.Software
    property date now: new Date()

    readonly property var parts: ({ calendar: "SonogonCalendar.qml", system: "SonogonSystem.qml", music: "SonogonMusic.qml", note: "SonogonNote.qml", dday: "SonogonDday.qml" })

    function read(text) {
        const first = { style: "wide", place: "left-top", size: 1, color: "#FF5B2E", h24: false, date: true, widgets: ["calendar", "system", "music"], side: "right", note: "", ddayName: "", ddayDate: "", dim: 0, blur: false, dark: false, hour: "", spots: {}, accent: "" };
        let got = {};
        try { got = JSON.parse(text) || {}; } catch (e) { }
        const good = {
            style: v => ["wide", "stack", "thin", "analog", "none"].includes(v), place: v => ["left-top", "top", "center", "left-bottom"].includes(v),
            size: v => v >= 0.5 && v <= 1.6, color: v => /^#[0-9a-fA-F]{6}$/.test(v), h24: v => typeof v === "boolean", date: v => typeof v === "boolean",
            widgets: v => Array.isArray(v), side: v => v === "left" || v === "right", note: v => typeof v === "string", ddayName: v => typeof v === "string", ddayDate: v => typeof v === "string",
            dim: v => v >= 0 && v <= 0.8, blur: v => typeof v === "boolean", dark: v => typeof v === "boolean", hour: v => v === "" || /^#[0-9a-fA-F]{6}$/.test(v), spots: v => v && typeof v === "object", accent: v => v === "" || /^#[0-9a-fA-F]{6}$/.test(v) };
        for (const k in first) if (k in got && good[k](got[k])) first[k] = got[k];
        first.widgets = first.widgets.filter((w, i, all) => face.parts[w] && all.indexOf(w) === i);
        const spots = {};                            // 직접 옮긴 자리: 남는 폭과 높이에서의 비율이라 화면 크기가 달라도 밖으로 나가지 않음
        for (const k of ["clock", ...first.widgets]) {
            const s = first.spots[k];
            if (Array.isArray(s) && s.length === 2 && s.every(n => typeof n === "number" && n >= 0 && n <= 1)) spots[k] = s;
        }
        first.spots = spots;
        return first;
    }
    function ms(n) { return still ? 0 : n; }

    Timer { interval: 1000; running: true; repeat: true; onTriggered: face.now = new Date() }

    readonly property real edge: Math.round(44 * unit)
    readonly property color ink: options.dark ? "#1a1a1a" : "#fff"                    // 밝은 배경에서는 어두운 글자
    readonly property var spot: options.spots.clock ?? null
    readonly property bool mirror: spot ? spot[0] > 0.66 : options.side === "left" && options.place.startsWith("left") && options.widgets.length > 0        // 위젯과 같은 쪽이면 시계가 반대쪽으로
    readonly property bool centered: spot ? spot[0] >= 0.34 && spot[0] <= 0.66 : !options.place.startsWith("left")
    readonly property string hour: options.h24 ? String(now.getHours()).padStart(2, "0") : String(now.getHours() % 12 || 12)
    readonly property string minute: String(now.getMinutes()).padStart(2, "0")

    // 나타날 때는 부드럽게, 사라질 때는 곧바로(암호 칸과 겹쳐 보이지 않게)
    component Fade: Item {
        id: fade
        property int late: 0
        property int from: 1                         // 들어오는 쪽
        property real slide: 0
        transform: Translate { x: fade.slide }
        opacity: 0
        states: State { name: "on"; when: face.resting; PropertyChanges { fade.opacity: 1 } }
        transitions: [
            Transition {
                to: "on"
                enabled: !face.still
                SequentialAnimation {
                    PropertyAction { target: fade; property: "slide"; value: 70 * face.unit * fade.from }
                    PauseAnimation { duration: fade.late }
                    ParallelAnimation {
                        NumberAnimation { target: fade; property: "opacity"; duration: 260 }
                        NumberAnimation { target: fade; property: "slide"; to: 0; duration: 480; easing.type: Easing.OutCubic }
                    }
                }
            },
            Transition { from: "on"; enabled: !face.still; NumberAnimation { target: fade; property: "opacity"; duration: 80 } }
        ]
    }

    // 미리보기에서 끌어 옮기기. 가운데와 가장자리에 가까우면 달라붙음
    component Grip: MouseArea {
        id: grip
        property string what
        property Item thing
        property real wide: thing.width
        property real high: thing.height
        property bool held: false
        property real heldX: 0
        property real heldY: 0
        property point start
        anchors.fill: parent
        z: 9
        enabled: face.editing
        visible: face.editing
        hoverEnabled: true
        preventStealing: true
        cursorShape: held ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        function snap(v, room) {
            v = Math.max(0, Math.min(room, v));
            for (const to of [face.edge, room / 2, room - face.edge]) if (Math.abs(v - to) < 16 && to >= 0) return to;
            return v;
        }
        onPressed: event => { const p = mapToItem(face, event.x, event.y); start = Qt.point(p.x - thing.x, p.y - thing.y); }
        onPositionChanged: event => {
            if (!pressed) return;
            const p = mapToItem(face, event.x, event.y), x = snap(p.x - start.x, face.width - wide), y = snap(p.y - start.y, face.height - high);
            if (!held && Math.abs(x - thing.x) + Math.abs(y - thing.y) < 6) return;
            heldX = x; heldY = y; held = true;
        }
        onReleased: {
            if (!held) return;
            face.placed(what, heldX / Math.max(1, face.width - wide), heldY / Math.max(1, face.height - high));
            held = false;
        }
        onCanceled: held = false
        Rectangle { anchors { fill: parent; margins: -6 } color: "transparent"; radius: 18; border { width: 4; color: face.point } visible: grip.held || grip.containsMouse }
        Rectangle { parent: face; z: 8; visible: grip.held && Math.abs(grip.heldX - (face.width - grip.wide) / 2) < 1; x: face.width / 2 - 1; width: 3; height: face.height; color: face.point }
        Rectangle { parent: face; z: 8; visible: grip.held && Math.abs(grip.heldY - (face.height - grip.high) / 2) < 1; y: face.height / 2 - 1; width: face.width; height: 3; color: face.point }
    }

    // ---------------------------------------------------------------- 시계

    Fade {
        id: clock
        visible: face.options.style !== "none"
        width: body.width
        height: body.height
        from: face.centered ? 0 : face.mirror ? 1 : -1
        x: clockGrip.held ? clockGrip.heldX : face.spot ? face.spot[0] * (face.width - width) : face.centered ? (face.width - width) / 2 : face.mirror ? face.width - width - face.edge : face.edge
        y: clockGrip.held ? clockGrip.heldY : face.spot ? face.spot[1] * (face.height - height) : face.options.place === "center" ? (face.height - height) / 2 : face.options.place === "left-bottom" ? face.height - height - face.edge : face.options.style === "analog" ? face.edge : face.edge * 0.7
        Grip { id: clockGrip; what: "clock"; thing: clock }
        layer.enabled: !face.software                // 밝은 배경에서도 흰 글자가 읽히게 옅은 그림자
        layer.effect: MultiEffect { shadowEnabled: true; shadowColor: face.options.dark ? "#fff" : "#000"; shadowOpacity: 0.45; shadowBlur: 0.7; shadowVerticalOffset: 2; autoPaddingEnabled: true }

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
                    color: face.options.hour || face.ink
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
                        color: index ? face.options.color : face.options.hour || face.ink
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
                color: face.tone.box
                border { width: Math.max(1, 2 * face.unit); color: face.tone.line }
                Repeater {
                    model: 12
                    Item {
                        required property int index
                        anchors.fill: parent
                        rotation: index * 30
                        Rectangle { anchors.horizontalCenter: parent.horizontalCenter; y: dial.width * 0.055; width: Math.max(2, dial.width * (parent.index % 3 ? 0.008 : 0.014)); height: dial.width * (parent.index % 3 ? 0.035 : 0.07); radius: width / 2; color: face.tone.ink; opacity: parent.index % 3 ? 0.5 : 1 }
                    }
                }
                component Hand: Item {
                    property real long_
                    property real wide
                    property color ink
                    anchors.fill: parent
                    Rectangle { anchors.horizontalCenter: parent.horizontalCenter; y: dial.width * (0.5 - parent.long_); width: dial.width * parent.wide; height: dial.width * (parent.long_ + 0.05); radius: width / 2; color: parent.ink; antialiasing: true }
                }
                Hand { long_: 0.24; wide: 0.03; ink: face.options.hour || face.tone.ink; rotation: (face.now.getHours() % 12) * 30 + face.now.getMinutes() / 2 }
                Hand { long_: 0.36; wide: 0.022; ink: face.options.color; rotation: face.now.getMinutes() * 6 + face.now.getSeconds() / 10 }
                Hand { long_: 0.39; wide: 0.006; ink: face.tone.soft; rotation: face.now.getSeconds() * 6 }
                Rectangle { anchors.centerIn: parent; width: dial.width * 0.05; height: width; radius: width / 2; color: face.tone.ink }
            }
            Text {
                visible: face.options.date
                x: body.place(width)
                text: face.now.toLocaleDateString(Qt.locale("ko_KR"), "M월 d일 dddd")
                color: face.ink
                font.pixelSize: Math.round(30 * face.unit * Math.min(1.15, face.options.size))
                font.weight: Font.Medium
            }
        }
    }

    // ---------------------------------------------------------------- 위젯. 하나를 읽지 못해도 나머지는 그대로 나옴
    // 직접 옮기지 않은 위젯은 고른 쪽에 위에서부터 차례로 놓임

    readonly property bool west: options.side === "left"
    readonly property string chosen: options.widgets.join()           // 다른 값이 바뀔 때는 위젯을 다시 만들지 않게
    property real shrink: 1                          // 많이 골라도 화면 밖으로 나가지 않게
    function arrange() {
        const stack = [];
        for (let i = 0; i < tiles.count; i++) { const t = tiles.itemAt(i); if (t && t.shown && !t.free) stack.push(t); }
        let high = -12;
        for (const t of stack) high += t.height + 12;
        shrink = Math.min(1, (height - 2 * edge) / Math.max(1, high));
        let y = edge;
        for (const t of stack) { t.queue = y; y += (t.height + 12) * shrink; }
    }
    onWidthChanged: Qt.callLater(arrange)
    onHeightChanged: Qt.callLater(arrange)
    onOptionsChanged: Qt.callLater(arrange)

    Repeater {
        id: tiles
        model: face.chosen ? face.chosen.split(",") : []
        onItemAdded: Qt.callLater(face.arrange)
        Fade {
            id: tile
            required property string modelData
            required property int index
            readonly property var spot: face.options.spots[modelData] ?? null
            readonly property bool free: spot !== null || grip.held
            readonly property bool full: content.status === Loader.Ready && content.item.shown
            readonly property bool shown: full || face.editing                          // 옮길 때는 비어 있는 위젯(음악, 메모)도 자리를 보여 줌
            property real queue: face.edge
            onHeightChanged: Qt.callLater(face.arrange)
            onShownChanged: Qt.callLater(face.arrange)
            late: Math.min(index, 4) * 50
            from: spot ? (spot[0] < 0.34 ? -1 : spot[0] > 0.66 ? 1 : 0) : face.west ? -1 : 1
            visible: shown
            width: Math.round(Math.max(270, Math.min(360, face.width * 0.24)))
            height: full ? content.item.implicitHeight + 32 : 56
            scale: free ? 1 : face.shrink
            transformOrigin: Item.TopLeft
            x: grip.held ? grip.heldX : spot ? spot[0] * (face.width - width) : face.west ? face.edge : face.width - width * scale - face.edge
            y: grip.held ? grip.heldY : spot ? spot[1] * (face.height - height) : queue
            z: grip.held ? 2 : 1
            Rectangle { anchors.fill: parent; radius: 16; color: face.tone.box }
            Text { visible: !tile.full; anchors.centerIn: parent; text: ({ music: "음악 (재생 중일 때 나옴)", note: "메모 (비어 있음)", dday: "기념일" })[tile.modelData] ?? ""; color: face.tone.soft; font.pixelSize: 18 }
            Loader {
                id: content
                visible: tile.full
                Kirigami.Theme.inherit: false                 // 음악과 배터리는 KDE의 부품이라 테마 색을 씀
                Kirigami.Theme.colorSet: face.light ? Kirigami.Theme.Window : Kirigami.Theme.Complementary
                Kirigami.Theme.textColor: face.tone.ink
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }          // 높이는 내용이 정함
                source: face.parts[tile.modelData]
                onLoaded: {
                    if ("options" in item) item.options = Qt.binding(() => face.options);
                    if ("tone" in item) item.tone = Qt.binding(() => face.tone);
                }
            }
            Grip { id: grip; what: tile.modelData; thing: tile }
        }
    }
}
