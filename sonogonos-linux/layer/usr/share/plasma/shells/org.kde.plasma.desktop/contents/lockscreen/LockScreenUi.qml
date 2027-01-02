// SonogonOS 잠금 화면: 배경화면 위에 시계와 위젯('설정 → 꾸미기 → 잠금화면'에서 고름). 누르면 둘 다 사라지고 배경이 흐려지며 가운데에 암호 칸이 나옴.
// 암호를 정하지 않은 컴퓨터에서는 누르면 바로 열립니다.
// 암호 확인은 원래의 kscreenlocker가 합니다(authenticator). 이 파일을 읽지 못하면 kscreenlocker의 기본 화면이 대신 나옵니다.
import QtQuick
import QtQuick.Controls.Basic as Basic
import QtQuick.Effects
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import org.kde.plasma.private.keyboardindicator as KeyboardIndicator
import org.kde.plasma.private.sessions

Item {
    id: ui

    readonly property real unit: Math.max(0.6, Math.min(1.6, height / 1080))
    property bool open: false                        // 암호 칸이 나온 상태
    property bool ready: false                       // 처음 나타나는 동작을 시작했는지
    property bool leaving: false                     // 잠금이 풀려서 나가는 중
    readonly property bool resting: ready && !open && !leaving                       // 시계와 위젯이 보이는 상태
    readonly property bool card: open && !leaving                                   // 암호 칸이 보이는 상태
    function ms(n) { return Kirigami.Units.longDuration > 0 ? n : 0; }              // 시스템 설정에서 애니메이션을 끄면 동작 없이
    SystemPalette { id: palette }                    // 암호 칸도 화면 색(밝은 모드, 어두운 모드)을 따라감
    readonly property bool light: palette.window.hslLightness > 0.5
    readonly property color ink: light ? "#1a1a1a" : "#ffffff"
    property bool waiting: false                     // 암호를 확인하는 중
    property string message: ""
    property date now: new Date()

    Kirigami.Theme.inherit: false
    Kirigami.Theme.colorSet: Kirigami.Theme.Complementary

    function show() {
        if (open || leaving) return;
        open = true;
        message = "";
        Window.window?.requestActivate();
        box.forceActiveFocus();
        authenticator.startAuthenticating();
    }
    function hide() {
        open = false;
        box.clear();
        box.echoMode = TextInput.Password;
        front.forceActiveFocus();
    }
    function send() {
        if (waiting || leaving || again.running) return;
        waiting = true;
        message = "";
        authenticator.respond(box.text);
    }

    Connections {
        target: authenticator
        function onSucceeded() { ui.waiting = false; ui.leaving = true; leave.restart(); }
        function onFailed(kind) {
            if (kind != 0) return;                   // 지문 같은 다른 방식의 실패
            ui.waiting = false;
            ui.message = "암호가 올바르지 않습니다. 다시 입력해 주세요.";
            box.clear();
            again.restart();
            shake.restart();
        }
        function onInfoMessageChanged() { if (authenticator.infoMessage) ui.message = authenticator.infoMessage; }
        function onErrorMessageChanged() { if (authenticator.errorMessage) ui.message = authenticator.errorMessage; }
    }
    Connections {
        target: root
        function onClearPassword() { box.clear(); }
    }
    SessionManagement {
        id: session
        onAboutToSuspend: ui.hide()
    }
    KeyboardIndicator.KeyState { id: caps; key: Qt.Key_CapsLock }

    Timer { id: leave; interval: ui.ms(240) + 10; onTriggered: Qt.quit() }          // 애니메이션이 어떻게 되든 이 시간 뒤에는 반드시 열림
    Timer { id: again; interval: 1500; onTriggered: { authenticator.startAuthenticating(); box.forceActiveFocus(); } }
    Timer { interval: 1000; running: true; repeat: true; onTriggered: ui.now = new Date() }
    Timer { interval: 30000; running: ui.open && !ui.waiting; repeat: true; onTriggered: if (!box.text.length) ui.hide() }

    readonly property real edge: Math.round(44 * unit)
    readonly property color point: face.item?.point ?? "#FF5B2E"                                // 꾸미기에서 고른 색
    readonly property real dim: face.item?.options.dim ?? 0                                  // 고른 만큼 배경을 어둡게, 흐리게
    readonly property bool soft: face.item?.options.blur ?? false

    readonly property bool software: GraphicsInfo.api === GraphicsInfo.Software      // 그래픽 가속이 없으면 흐림 효과 대신 더 어둡게

    // 암호 칸이 나올 때는 배경을 흐리고 어둡게
    MultiEffect {
        anchors.fill: parent
        source: wallpaper
        visible: !ui.software && opacity > 0
        opacity: ui.card || ui.soft ? 1 : 0
        blurEnabled: true
        blurMax: 64
        blur: 1
        autoPaddingEnabled: false
        Behavior on opacity { NumberAnimation { duration: ui.ms(240); easing.type: Easing.OutCubic } }
    }
    Rectangle {
        anchors.fill: parent
        color: "#000"
        opacity: ui.card ? Math.max(ui.dim, ui.software ? 0.75 : 0.35) : ui.dim
        Behavior on opacity { NumberAnimation { duration: ui.ms(240) } }
    }

    // ---------------------------------------------------------------- 누르거나 글자를 치면 암호 칸이 나옴

    FocusScope {
        id: front
        anchors.fill: parent
        focus: true
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Escape) return;
            ui.show();
            if (event.text.length && event.text.charCodeAt(0) > 32 && event.key !== Qt.Key_Delete) box.insert(0, event.text);        // 바로 암호를 치기 시작해도 첫 글자를 잃지 않게
            event.accepted = true;
        }

        MouseArea {
            anchors.fill: parent
            onClicked: ui.open ? ui.hide() : ui.show()
            onWheel: ui.show()
        }
    }

    // 시계와 위젯(SonogonFace.qml). 읽지 못하면 간단한 시계만 나오고, 잠금은 그대로 풀 수 있음
    Loader { id: chosen; source: "SonogonOptions.qml" }
    Loader {
        id: face
        anchors.fill: parent
        source: "SonogonFace.qml"
        onLoaded: {
            item.text = Qt.binding(() => chosen.item?.face ?? "");
            item.unit = Qt.binding(() => ui.unit);
            item.resting = Qt.binding(() => ui.resting);
            item.still = Qt.binding(() => ui.ms(1) === 0);
        }
    }
    Text {
        visible: face.status === Loader.Error && ui.resting
        x: ui.edge; y: ui.edge
        text: Qt.formatTime(ui.now, "h:mm")
        color: "#fff"
        font { pixelSize: 120; weight: Font.Bold }
    }

    // ---------------------------------------------------------------- 암호

    Rectangle {
        x: sign.x - 24; y: sign.y - 24
        width: sign.width + 48; height: sign.height + 48
        radius: 20
        color: ui.light ? "#f7ffffff" : "#f21a1a1a"
        opacity: sign.opacity
        visible: sign.visible
        scale: sign.scale
        MouseArea { anchors.fill: parent }           // 카드 안을 눌렀을 때는 닫히지 않게
    }
    ColumnLayout {
        id: sign
        property real shift: 0
        width: 320
        x: (ui.width - width) / 2 + shift
        y: (ui.height - height) / 2 + (ui.open ? 0 : 40 * ui.unit)
        Behavior on y { NumberAnimation { duration: ui.ms(340); easing.type: Easing.OutCubic } }
        spacing: 12
        enabled: ui.card
        visible: ui.card || opacity > 0
        opacity: 0
        states: State { name: "on"; when: ui.card; PropertyChanges { sign.opacity: 1 } }
        transitions: [                                          // 시계와 위젯이 사라진 다음에 나오고, 닫힐 때는 곧바로 사라짐
            Transition { to: "on"; SequentialAnimation { PauseAnimation { duration: ui.ms(60) } NumberAnimation { target: sign; property: "opacity"; duration: ui.ms(170) } } },
            Transition { from: "on"; NumberAnimation { target: sign; property: "opacity"; duration: ui.ms(ui.leaving ? 200 : 80) } }
        ]
        scale: ui.leaving ? 1.12 : ui.open ? 1 : 0.86           // 나올 때는 살짝 튀듯 커지고, 열리면 앞으로 다가오며 사라짐
        Behavior on scale { NumberAnimation { duration: ui.ms(ui.leaving ? 230 : 360); easing.type: ui.leaving ? Easing.OutCubic : Easing.OutBack; easing.overshoot: 1.4 } }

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
            color: face.item?.tone.accent ?? (ui.light ? "#C23A10" : "#FF8A68")
            font.pixelSize: 16
            font.weight: Font.Medium
        }
        Text {
            Layout.fillWidth: true
            Layout.bottomMargin: 6
            text: kscreenlocker_userName
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: ui.ink
            font.pixelSize: 32
            font.weight: Font.Bold
        }
        Basic.TextField {
            id: box
            Layout.fillWidth: true
            implicitHeight: 52
            leftPadding: 22
            rightPadding: 92
            enabled: !ui.waiting
            echoMode: TextInput.Password
            inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            placeholderText: "암호"
            placeholderTextColor: ui.light ? "#5c5c5c" : "#b8b8b8"
            readonly property bool dots: echoMode === TextInput.Password
            color: dots ? "transparent" : ui.ink          // 가린 암호는 아래의 점으로 직접 그림
            selectionColor: dots ? "transparent" : ui.point
            selectedTextColor: color
            onTextChanged: {
                while (marks.count > length) marks.remove(marks.count - 1);
                if (marks.count < length) { while (marks.count < length) marks.append({}); glow.restart(); }
            }
            ListModel { id: marks }
            cursorDelegate: Rectangle {
                width: 2; color: ui.point
                visible: box.activeFocus && !box.dots && blink.on
            }
            Timer { id: blink; property bool on: true; interval: 530; running: box.activeFocus; repeat: true; onTriggered: on = !on }
            font.pixelSize: 17
            verticalAlignment: TextInput.AlignVCenter
            Accessible.name: "암호"
            onAccepted: ui.send()
            Keys.onEscapePressed: ui.hide()
            background: Rectangle {
                radius: height / 2
                color: ui.light ? "#ececec" : "#2e2e2e"
                border.width: box.activeFocus ? 2 : 0
                border.color: ui.point
                Rectangle {                          // 글자를 넣을 때마다 테두리가 번지듯 퍼짐
                    id: ripple
                    anchors.centerIn: parent
                    width: parent.width; height: parent.height
                    radius: height / 2
                    color: "transparent"
                    border { width: 2; color: ui.point }
                    opacity: 0
                    ParallelAnimation {
                        id: glow
                        NumberAnimation { target: ripple; property: "opacity"; from: 0.55; to: 0; duration: ui.ms(340) }
                        NumberAnimation { target: ripple; property: "width"; from: box.width; to: box.width + 16; duration: ui.ms(340); easing.type: Easing.OutCubic }
                        NumberAnimation { target: ripple; property: "height"; from: box.height; to: box.height + 16; duration: ui.ms(340); easing.type: Easing.OutCubic }
                    }
                }
            }
            Item {                                   // 점: 하나씩 튀어나오고, 확인하는 동안 물결침
                visible: box.dots && box.length > 0
                clip: true
                anchors { left: parent.left; leftMargin: 20; right: parent.right; rightMargin: 92; top: parent.top; bottom: parent.bottom }
                Rectangle { visible: box.selectedText.length > 0; x: line.x - 4; width: line.width + 8; height: 28; radius: 8; anchors.verticalCenter: parent.verticalCenter; color: "#80FF5B2E" }
                Row {
                    id: line
                    spacing: 7
                    anchors.verticalCenter: parent.verticalCenter
                    x: Math.min(2, parent.width - width - 10)
                    Behavior on x { NumberAnimation { duration: ui.ms(120) } }
                    Repeater {
                        model: marks
                        Rectangle {
                            id: dot
                            required property int index
                            width: 11; height: 11; radius: 5.5
                            color: ui.ink
                            transform: Translate { id: hop }
                            NumberAnimation on scale { from: 0; to: 1; duration: ui.ms(260); easing.type: Easing.OutBack; easing.overshoot: 3 }
                            ColorAnimation on color { from: ui.point; to: ui.ink; duration: ui.ms(420) }
                            SequentialAnimation {
                                running: ui.waiting && ui.ms(1) > 0
                                loops: Animation.Infinite
                                onStopped: hop.y = 0
                                PauseAnimation { duration: dot.index % 12 * 60 }
                                NumberAnimation { target: hop; property: "y"; to: -7; duration: 150; easing.type: Easing.OutQuad }
                                NumberAnimation { target: hop; property: "y"; to: 0; duration: 150; easing.type: Easing.InQuad }
                                PauseAnimation { duration: 700 - dot.index % 12 * 60 }
                            }
                        }
                    }
                }
                Rectangle { x: line.x + line.width + 5; anchors.verticalCenter: parent.verticalCenter; width: 2; height: 20; color: ui.point; visible: box.activeFocus && blink.on }
            }
            component Small: Basic.AbstractButton {
                property string glyph
                property color fill: "transparent"
                width: 40
                height: 40
                anchors.verticalCenter: parent.verticalCenter
                background: Rectangle { radius: height / 2; color: parent.fill; border.width: parent.activeFocus ? 2 : 0; border.color: ui.ink; opacity: parent.down ? 0.7 : 1 }
                contentItem: Item { Kirigami.Icon { anchors.centerIn: parent; width: 18; height: 18; source: glyph; color: parent.parent.fill.a > 0 ? "#fff" : ui.ink; isMask: true } }
            }
            Small {
                anchors { right: go.left; rightMargin: 2 }
                visible: box.text.length > 0
                glyph: box.echoMode === TextInput.Password ? "view-visible" : "view-hidden"
                Accessible.name: "암호 보기"
                focusPolicy: Qt.TabFocus
                onClicked: box.echoMode = box.echoMode === TextInput.Password ? TextInput.Normal : TextInput.Password
            }
            Small {
                id: go
                anchors { right: parent.right; rightMargin: 6 }
                fill: ui.point
                glyph: "go-next"
                Accessible.name: "로그인"
                focusPolicy: Qt.TabFocus
                onClicked: ui.send()
            }
        }
        Text {
            Layout.fillWidth: true
            Layout.minimumHeight: 24
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: ui.message || (ui.waiting ? "확인하는 중…" : caps.locked ? "Caps Lock이 켜져 있습니다." : "")
            color: ui.ink
            font.pixelSize: 15
            font.weight: Font.Medium
        }
    }

    // ---------------------------------------------------------------- 오른쪽 아래

    Basic.AbstractButton {
        anchors { right: parent.right; bottom: parent.bottom; margins: 24 }
        visible: ui.card && root.suspendToRamSupported
        width: 40; height: 40
        Accessible.name: "절전"
        onClicked: root.suspendToRam()
        background: Rectangle { radius: 20; color: parent.hovered || parent.activeFocus ? "#59ffffff" : "#80000000" }
        contentItem: Item { Kirigami.Icon { anchors.centerIn: parent; width: 20; height: 20; source: "system-suspend"; color: "#fff"; isMask: true } }
    }
    Loader {
        z: 2
        active: root.viewVisible
        source: "LockOsd.qml"
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 80 }
    }

    // 부팅 화면의 검은 바탕에서 배경화면이 서서히 떠오르고, 이어서 시계와 위젯이 들어옴
    Rectangle {
        id: veil
        anchors.fill: parent
        z: 5
        color: "#000"
        visible: opacity > 0
        NumberAnimation on opacity { from: 1; to: 0; duration: ui.ms(900); easing.type: Easing.InOutQuad }
    }
    Timer { interval: ui.ms(250) + 1; running: true; onTriggered: ui.ready = true }
    Component.onCompleted: front.forceActiveFocus()
}
