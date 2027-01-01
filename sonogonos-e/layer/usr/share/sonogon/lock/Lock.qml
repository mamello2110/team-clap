// SonogonOS E 잠금 화면과 로그인 화면: 배경화면 위에 시계와 위젯. 누르거나 글자를 치면 배경이 흐려지며 가운데에 암호 칸이 나옴.
// 암호를 정하지 않은 컴퓨터에서는 누르면 바로 열립니다. 암호는 host(lock-face, greeter)에 넘기기만 하고, 여기서는 확인하지 않음.
// 시계와 위젯(SonogonFace.qml)은 S의 것을 build/shared.sh가 색만 바꿔서 옆에 둠
import QtQuick
import QtQuick.Controls.Basic as Basic
import QtQuick.Effects
import QtQuick.Layouts

Item {
    id: ui
    readonly property real unit: Math.max(0.6, Math.min(1.6, height / 1080))
    property bool open: false                        // 암호 칸이 나온 상태
    property bool ready: false
    property bool leaving: false                     // 잠금이 풀려서 나가는 중
    property bool waiting: false                     // 암호를 확인하는 중
    property string message: ""
    property date now: new Date()
    readonly property bool resting: ready && !open && !leaving
    readonly property bool card: open && !leaving
    readonly property bool light: host.light
    readonly property color ink: light ? "#16211F" : "#EAF3EF"
    readonly property color mint: "#12A67C"
    readonly property bool software: GraphicsInfo.api === GraphicsInfo.Software
    readonly property real edge: Math.round(44 * unit)

    function show() {
        if (open || leaving || waiting) return;
        message = "";
        if (!host.needsPassword) { waiting = true; host.submit(""); return; }
        open = true;
        box.forceActiveFocus();
    }
    function hide() {
        open = false;
        box.clear();
        box.echoMode = TextInput.Password;
        front.forceActiveFocus();
    }
    function send() {
        if (waiting || leaving || !box.text.length) return;
        waiting = true;
        message = "";
        host.submit(box.text);
    }
    function enter() {                               // 화면에 나타날 때마다
        open = leaving = waiting = false;
        box.clear();
        veil.opacity = 1; lift.restart(); begin.restart();
        front.forceActiveFocus();
    }

    Connections {
        target: host
        function onPassed() { ui.waiting = false; ui.leaving = true; leave.restart(); }
        function onRefused(text) {
            ui.waiting = false;
            ui.open = true;
            ui.message = text;
            box.clear();
            box.forceActiveFocus();
            shake.restart();
        }
        function onShown() { ui.enter(); }
    }
    Timer { id: leave; interval: 260; onTriggered: host.finished() }
    Timer { interval: 1000; running: true; repeat: true; onTriggered: ui.now = new Date() }
    Timer { interval: 30000; running: ui.open && !ui.waiting; repeat: true; onTriggered: if (!box.text.length) ui.hide() }

    Rectangle { anchors.fill: parent; color: ui.light ? "#DDF1EA" : "#0E1614" }
    Image { id: wallpaper; anchors.fill: parent; source: host.wallpaper; fillMode: Image.PreserveAspectCrop; sourceSize: Qt.size(1920, 1200); asynchronous: false }
    MultiEffect {
        anchors.fill: parent
        source: wallpaper
        visible: !ui.software && opacity > 0
        opacity: ui.card ? 1 : 0
        blurEnabled: true
        blurMax: 64
        blur: 1
        autoPaddingEnabled: false
        Behavior on opacity { NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
    }
    Rectangle {
        anchors.fill: parent
        color: ui.light ? "#0c5943" : "#000"
        opacity: ui.card ? (ui.software ? 0.6 : 0.22) : 0
        Behavior on opacity { NumberAnimation { duration: 240 } }
    }

    FocusScope {
        id: front
        anchors.fill: parent
        focus: true
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Escape) return;
            ui.show();
            if (ui.open && event.text.length && event.text.charCodeAt(0) > 32 && event.key !== Qt.Key_Delete) box.insert(0, event.text);      // 바로 암호를 쳐도 첫 글자를 잃지 않게
            event.accepted = true;
        }
        MouseArea { anchors.fill: parent; onClicked: ui.open ? ui.hide() : ui.show() }
    }

    Loader {
        id: face
        anchors.fill: parent
        source: "SonogonFace.qml"
        onLoaded: {
            item.text = Qt.binding(() => host.face);
            item.unit = Qt.binding(() => ui.unit);
            item.resting = Qt.binding(() => ui.resting);
        }
    }
    Text {                                           // 위젯을 읽지 못해도 시각은 보이게
        visible: face.status === Loader.Error && ui.resting
        x: ui.edge; y: ui.edge
        text: Qt.formatTime(ui.now, "h:mm")
        color: ui.light ? "#0c5943" : "#fff"
        font { pixelSize: 120; weight: Font.Bold }
    }

    // ---------------------------------------------------------------- 암호

    Rectangle {
        x: sign.x - 28; y: sign.y - 26
        width: sign.width + 56; height: sign.height + 44
        radius: 24
        color: ui.light ? "#f7ffffff" : "#f21a2522"
        opacity: sign.opacity
        visible: sign.visible
        scale: sign.scale
        MouseArea { anchors.fill: parent }
    }
    ColumnLayout {
        id: sign
        property real shift: 0
        width: 320
        x: (ui.width - width) / 2 + shift
        y: (ui.height - height) / 2 + (ui.open ? 0 : 40 * ui.unit)
        Behavior on y { NumberAnimation { duration: 340; easing.type: Easing.OutCubic } }
        spacing: 12
        enabled: ui.card
        visible: ui.card || opacity > 0
        opacity: 0
        states: State { name: "on"; when: ui.card; PropertyChanges { sign.opacity: 1 } }
        transitions: [
            Transition { to: "on"; SequentialAnimation { PauseAnimation { duration: 60 } NumberAnimation { target: sign; property: "opacity"; duration: 170 } } },
            Transition { from: "on"; NumberAnimation { target: sign; property: "opacity"; duration: ui.leaving ? 200 : 80 } }
        ]
        scale: ui.leaving ? 1.12 : ui.open ? 1 : 0.86
        Behavior on scale { NumberAnimation { duration: ui.leaving ? 230 : 360; easing.type: ui.leaving ? Easing.OutCubic : Easing.OutBack; easing.overshoot: 1.4 } }
        SequentialAnimation {
            id: shake
            loops: 2
            NumberAnimation { target: sign; property: "shift"; to: 9; duration: 50 }
            NumberAnimation { target: sign; property: "shift"; to: -9; duration: 90 }
            NumberAnimation { target: sign; property: "shift"; to: 0; duration: 50 }
        }

        Text {
            Layout.fillWidth: true
            text: ui.now.getHours() < 5 ? "늦은 밤이에요" : ui.now.getHours() < 12 ? "좋은 아침이에요" : ui.now.getHours() < 18 ? "좋은 오후예요" : "좋은 저녁이에요"
            color: ui.light ? "#0B7D5B" : "#5FD9B5"
            font { pixelSize: 16; weight: Font.Medium }
        }
        Text {
            Layout.fillWidth: true
            Layout.bottomMargin: 6
            text: host.userName
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: ui.ink
            font { pixelSize: 32; weight: Font.Bold }
        }
        Basic.TextField {
            id: box
            Layout.fillWidth: true
            implicitHeight: 52
            leftPadding: 22
            rightPadding: 92
            readOnly: ui.waiting
            echoMode: TextInput.Password
            inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            placeholderText: "암호"
            placeholderTextColor: ui.light ? "#5c6a65" : "#a9b8b2"
            maximumLength: 200
            readonly property bool dots: echoMode === TextInput.Password
            color: dots ? "transparent" : ui.ink
            selectionColor: dots ? "transparent" : ui.mint
            selectedTextColor: color
            onTextChanged: {
                while (marks.count > length) marks.remove(marks.count - 1);
                if (marks.count < length) { while (marks.count < length) marks.append({}); glow.restart(); }
            }
            ListModel { id: marks }
            cursorDelegate: Rectangle { width: 2; color: ui.mint; visible: box.activeFocus && !box.dots && blink.on }
            Timer { id: blink; property bool on: true; interval: 530; running: box.activeFocus; repeat: true; onTriggered: on = !on }
            font.pixelSize: 17
            verticalAlignment: TextInput.AlignVCenter
            Accessible.name: "암호"
            onAccepted: ui.send()
            Keys.onEscapePressed: ui.hide()
            background: Rectangle {
                radius: height / 2
                color: ui.light ? "#E6EFEC" : "#2A3834"
                border.width: box.activeFocus ? 2 : 0
                border.color: ui.mint
                Rectangle {                          // 글자를 넣을 때마다 테두리가 번지듯 퍼짐
                    id: ripple
                    anchors.centerIn: parent
                    width: parent.width; height: parent.height
                    radius: height / 2
                    color: "transparent"
                    border { width: 2; color: ui.mint }
                    opacity: 0
                    ParallelAnimation {
                        id: glow
                        NumberAnimation { target: ripple; property: "opacity"; from: 0.55; to: 0; duration: 340 }
                        NumberAnimation { target: ripple; property: "width"; from: box.width; to: box.width + 16; duration: 340; easing.type: Easing.OutCubic }
                        NumberAnimation { target: ripple; property: "height"; from: box.height; to: box.height + 16; duration: 340; easing.type: Easing.OutCubic }
                    }
                }
            }
            Item {                                   // 점: 하나씩 튀어나오고, 확인하는 동안 물결침
                visible: box.dots && box.length > 0
                clip: true
                anchors { left: parent.left; leftMargin: 20; right: parent.right; rightMargin: 92; top: parent.top; bottom: parent.bottom }
                Row {
                    id: line
                    spacing: 7
                    anchors.verticalCenter: parent.verticalCenter
                    x: Math.min(2, parent.width - width - 10)
                    Behavior on x { NumberAnimation { duration: 120 } }
                    Repeater {
                        model: marks
                        Rectangle {
                            id: dot
                            required property int index
                            width: 11; height: 11; radius: 5.5
                            color: ui.ink
                            transform: Translate { id: hop }
                            NumberAnimation on scale { from: 0; to: 1; duration: 260; easing.type: Easing.OutBack; easing.overshoot: 3 }
                            ColorAnimation on color { from: "#12A67C"; to: ui.ink; duration: 420 }
                            SequentialAnimation {
                                running: ui.waiting
                                loops: Animation.Infinite
                                onStopped: hop.y = 0
                                PauseAnimation { duration: Math.max(0, dot.index % 12 * 60) }
                                NumberAnimation { target: hop; property: "y"; to: -7; duration: 150; easing.type: Easing.OutQuad }
                                NumberAnimation { target: hop; property: "y"; to: 0; duration: 150; easing.type: Easing.InQuad }
                                PauseAnimation { duration: 700 - Math.max(0, dot.index % 12 * 60) }
                            }
                        }
                    }
                }
                Rectangle { x: line.x + line.width + 5; anchors.verticalCenter: parent.verticalCenter; width: 2; height: 20; color: ui.mint; visible: box.activeFocus && blink.on }
            }
            component Small: Basic.AbstractButton {
                property string glyph
                property bool filled: false
                width: 40; height: 40
                focusPolicy: Qt.NoFocus
                anchors.verticalCenter: parent.verticalCenter
                background: Rectangle { radius: 20; color: parent.filled ? ui.mint : "transparent"; opacity: parent.down ? 0.7 : 1 }
                contentItem: Glyph { name: parent.glyph; ink: parent.filled ? "#fff" : ui.ink }
            }
            Small {
                anchors { right: go.left; rightMargin: 2 }
                visible: box.text.length > 0
                glyph: box.dots ? "eye" : "eye-off"
                Accessible.name: "암호 보기"
                onClicked: box.echoMode = box.dots ? TextInput.Normal : TextInput.Password
            }
            Small {
                id: go
                anchors { right: parent.right; rightMargin: 6 }
                filled: true
                glyph: "go"
                Accessible.name: "열기"
                onClicked: ui.send()
            }
        }
        Text {
            Layout.fillWidth: true
            Layout.minimumHeight: 24
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: ui.message || (ui.waiting ? "확인하는 중…" : host.caps ? "Caps Lock이 켜져 있습니다." : "")
            color: ui.ink
            font { pixelSize: 15; weight: Font.Medium }
        }
    }

    Text {                                           // 누른 뒤 바탕화면을 기다리는 동안
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 60 * ui.unit }
        visible: ui.waiting && !ui.open
        text: "여는 중…"
        color: "#fff"
        font { pixelSize: 20; weight: Font.Medium }
    }
    Row {                                            // 오른쪽 아래: 절전, 끄기 (끄기는 로그인 화면에서만)
        anchors { right: parent.right; bottom: parent.bottom; margins: 24 }
        spacing: 10
        visible: ui.card
        component Round: Basic.AbstractButton {
            property string glyph
            width: 44; height: 44
            focusPolicy: Qt.NoFocus
            background: Rectangle { radius: 22; color: parent.hovered ? "#8016211F" : "#a016211F" }
            contentItem: Glyph { name: parent.glyph; ink: "#fff" }
        }
        Round { glyph: "moon"; Accessible.name: "절전"; onClicked: { ui.hide(); host.sleep(); } }
        Round { glyph: "off"; visible: host.canPowerOff; Accessible.name: "끄기"; onClicked: host.powerOff() }
    }

    Rectangle {                                      // 검은 바탕에서 배경화면이 서서히 떠오름
        id: veil
        anchors.fill: parent
        color: "#000"
        visible: opacity > 0
        NumberAnimation { id: lift; target: veil; property: "opacity"; from: host.fresh ? 1 : 0.55; to: 0; duration: host.fresh ? 900 : 320; easing.type: Easing.InOutQuad }
    }
    Timer { id: begin; interval: host.fresh ? 250 : 60; onTriggered: ui.ready = true }
    Component.onCompleted: front.forceActiveFocus()
}
