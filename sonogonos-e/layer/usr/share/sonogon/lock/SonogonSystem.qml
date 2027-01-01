// 인터넷, CPU, 메모리, (있으면) 배터리. 값은 lock-face와 greeter가 넣음 (face.py)
import QtQuick

Column {
    id: all
    property bool shown: true
    property var tone: ({ ink: "#fff", soft: "#a8a8a8", accent: "#5FD9B5", track: "#33413C" })
    spacing: 12
    Row {
        spacing: 8
        Glyph { width: 22; height: 22; name: "net"; ink: all.tone.ink; opacity: host.online ? 1 : 0.4 }
        Text { text: host.online ? "인터넷 연결됨" : "인터넷 연결 안 됨"; color: all.tone.ink; font.pixelSize: 14; anchors.verticalCenter: parent.verticalCenter }
        Glyph { width: 22; height: 22; name: "battery"; ink: all.tone.ink; visible: host.battery >= 0 }
        Text { visible: host.battery >= 0; text: host.battery + "%" + (host.charging ? " 충전 중" : ""); color: all.tone.ink; font.pixelSize: 14; anchors.verticalCenter: parent.verticalCenter }
    }
    component Bar: Item {
        property string name
        property real value
        width: all.width; height: 30
        Text { text: name; color: all.tone.ink; font.pixelSize: 14 }
        Text { anchors.right: parent.right; text: Math.round(value) + "%"; color: all.tone.soft; font.pixelSize: 14 }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width; height: 5; radius: 3; color: all.tone.track
            Rectangle { width: parent.width * Math.max(0, Math.min(1, value / 100)); height: 5; radius: 3; color: "#12A67C"; Behavior on width { NumberAnimation { duration: 300 } } }
        }
    }
    Bar { name: "CPU"; value: host.cpu }
    Bar { name: "메모리"; value: host.memory }
}
