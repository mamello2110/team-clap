// 인터넷, CPU, 메모리, (있으면) 배터리
import QtQuick
import org.kde.breeze.components
import org.kde.kirigami as Kirigami
import org.kde.ksysguard.sensors as Sensors
import org.kde.plasma.networkmanagement as Network

Column {
    id: all
    property bool shown: true
    property var tone: ({ ink: "#fff", soft: "#a8a8a8", accent: "#FF8A68", track: "#3a3a3a" })          // 밝은 모드, 어두운 모드의 색 (SonogonFace.qml)
    spacing: 12
    Network.ConnectionIcon { id: net }
    Network.NetworkStatus { id: status }
    Sensors.Sensor { id: cpu; sensorId: "cpu/all/usage" }
    Sensors.Sensor { id: memory; sensorId: "memory/physical/usedPercent" }

    Row {
        spacing: 10
        Kirigami.Icon { width: 20; height: 20; source: net.connectionIcon; color: all.tone.ink; isMask: true }
        Text { text: status.connectivity === Network.NetworkStatus.Full || net.connectionIcon.indexOf("disconnected") < 0 && net.connectionIcon.indexOf("unavailable") < 0 ? "인터넷 연결됨" : "인터넷 연결 안 됨"; color: all.tone.ink; font.pixelSize: 14; anchors.verticalCenter: parent.verticalCenter }
        Battery { anchors.verticalCenter: parent.verticalCenter }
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
            Rectangle { width: parent.width * Math.max(0, Math.min(1, value / 100)); height: 5; radius: 3; color: all.tone.point ?? "#FF5B2E"; Behavior on width { NumberAnimation { duration: 300 } } }
        }
    }
    Bar { name: "CPU"; value: cpu.value ?? 0 }
    Bar { name: "메모리"; value: memory.value ?? 0 }
}
