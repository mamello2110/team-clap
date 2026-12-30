// SonogonOS 잠금 화면: 배경화면 위에 왼쪽 위 시계, 오른쪽 위젯. 누르면 둘 다 사라지고 배경이 흐려지며 가운데에 암호 칸이 나옴.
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
    property bool waiting: false                     // 암호를 확인하는 중
    property string message: ""
    property date now: new Date()

    Kirigami.Theme.inherit: false
    Kirigami.Theme.colorSet: Kirigami.Theme.Complementary

    function show() {
        if (open) return;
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
        if (waiting || again.running || !box.text.length) return;
        waiting = true;
        message = "";
        authenticator.respond(box.text);
    }

    Connections {
        target: authenticator
        function onSucceeded() { Qt.quit(); }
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

    Timer { id: again; interval: 1500; onTriggered: { authenticator.startAuthenticating(); box.forceActiveFocus(); } }
    Timer { interval: 1000; running: true; repeat: true; onTriggered: ui.now = new Date() }
    Timer { interval: 30000; running: ui.open && !ui.waiting; repeat: true; onTriggered: if (!box.text.length) ui.hide() }

    readonly property real edge: Math.round(44 * unit)
    readonly property real side: Math.round(Math.max(270, Math.min(360, width * 0.24)))       // 오른쪽 칸의 너비

    readonly property bool software: GraphicsInfo.api === GraphicsInfo.Software      // 그래픽 가속이 없으면 흐림 효과 대신 더 어둡게

    // 배경화면은 그대로 두고, 암호 칸이 나올 때만 흐리고 어둡게
    MultiEffect {
        anchors.fill: parent
        source: wallpaper
        visible: !ui.software && opacity > 0
        opacity: ui.open ? 1 : 0
        blurEnabled: true
        blurMax: 64
        blur: 1
        autoPaddingEnabled: false
        Behavior on opacity { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }
    }
    Rectangle {
        anchors.fill: parent
        color: "#000"
        opacity: ui.open ? (ui.software ? 0.75 : 0.35) : 0
        Behavior on opacity { NumberAnimation { duration: 260 } }
    }

    // ---------------------------------------------------------------- 시계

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

        Column {
            x: ui.edge - (ui.open ? 60 * ui.unit : 0)
            y: ui.edge * 0.7
            opacity: ui.open ? 0 : 1
            Behavior on opacity { NumberAnimation { duration: 180 } }
            Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
            Row {
                Text {
                    id: hours
                    text: ui.now.getHours() % 12 || 12
                    color: "#fff"
                    font.pixelSize: Math.round(150 * ui.unit)
                    font.weight: Font.Bold
                    font.letterSpacing: -3 * ui.unit
                    lineHeight: 0.8
                }
                Item { width: hours.font.pixelSize * 0.14; height: 1 }
                Text {
                    text: String(ui.now.getMinutes()).padStart(2, "0")
                    color: "#FF5B2E"
                    font: hours.font
                    lineHeight: 0.8
                }
            }
            Text {
                text: ui.now.toLocaleDateString(Qt.locale("ko_KR"), "M월 d일 dddd")
                color: "#fff"
                font.pixelSize: Math.round(30 * ui.unit)
                font.weight: Font.Medium
            }
        }
    }

    // ---------------------------------------------------------------- 오른쪽 위젯. 하나를 읽지 못해도 나머지는 그대로 나옴

    Column {
        x: ui.width - width - ui.edge + (ui.open ? 60 * ui.unit : 0)
        y: ui.edge
        width: ui.side
        spacing: 12
        visible: opacity > 0
        opacity: ui.open ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: 180 } }
        Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
        Repeater {
            model: ["SonogonCalendar.qml", "SonogonSystem.qml", "SonogonMusic.qml"]
            Rectangle {
                required property string modelData
                width: ui.side
                height: content.item ? content.item.implicitHeight + 32 : 0
                visible: content.status === Loader.Ready && content.item.shown
                radius: 16
                color: "#d91a1a1a"
                Loader { id: content; anchors { fill: parent; margins: 16 } source: modelData }
            }
        }
    }

    // ---------------------------------------------------------------- 암호

    Rectangle {
        x: sign.x - 24; y: sign.y - 24
        width: sign.width + 48; height: sign.height + 48
        radius: 20
        color: "#f21a1a1a"
        opacity: sign.opacity
        visible: sign.visible
        MouseArea { anchors.fill: parent }           // 카드 안을 눌렀을 때는 닫히지 않게
    }
    ColumnLayout {
        id: sign
        property real shift: 0
        width: 320
        x: (ui.width - width) / 2 + shift
        y: (ui.height - height) / 2 + (ui.open ? 0 : 40 * ui.unit)
        Behavior on y { NumberAnimation { duration: 320; easing.type: Easing.OutCubic } }
        spacing: 12
        enabled: ui.open
        visible: opacity > 0
        opacity: ui.open ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 240 } }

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
            color: "#FF8A68"
            font.pixelSize: 16
            font.weight: Font.Medium
        }
        Text {
            Layout.fillWidth: true
            Layout.bottomMargin: 6
            text: kscreenlocker_userName
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: "#fff"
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
            placeholderTextColor: "#b8b8b8"
            color: "#fff"
            selectionColor: "#E85022"
            font.pixelSize: 17
            verticalAlignment: TextInput.AlignVCenter
            Accessible.name: "암호"
            onAccepted: ui.send()
            Keys.onEscapePressed: ui.hide()
            background: Rectangle {
                radius: height / 2
                color: "#2e2e2e"
                border.width: box.activeFocus ? 2 : 0
                border.color: "#FF5B2E"
            }
            component Small: Basic.AbstractButton {
                property string glyph
                property color fill: "transparent"
                width: 40
                height: 40
                anchors.verticalCenter: parent.verticalCenter
                background: Rectangle { radius: height / 2; color: parent.fill; border.width: parent.activeFocus ? 2 : 0; border.color: "#fff"; opacity: parent.down ? 0.7 : 1 }
                contentItem: Item { Kirigami.Icon { anchors.centerIn: parent; width: 18; height: 18; source: glyph; color: "#fff"; isMask: true } }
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
                fill: "#FF5B2E"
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
            color: "#fff"
            font.pixelSize: 15
            font.weight: Font.Medium
        }
    }

    // ---------------------------------------------------------------- 오른쪽 아래

    Basic.AbstractButton {
        anchors { right: parent.right; bottom: parent.bottom; margins: 24 }
        visible: ui.open && root.suspendToRamSupported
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

    opacity: 0
    NumberAnimation on opacity { to: 1; duration: 220 }
    Component.onCompleted: front.forceActiveFocus()
}
