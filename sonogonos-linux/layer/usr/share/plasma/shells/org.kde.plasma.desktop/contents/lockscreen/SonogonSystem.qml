// 인터넷, CPU, 메모리, (있으면) 배터리
import QtQuick
import org.kde.breeze.components
import org.kde.kirigami as Kirigami
import org.kde.ksysguard.sensors as Sensors
import org.kde.plasma.networkmanagement as Network

Column {
    id: all
    property bool shown: true
    spacing: 12
    Network.ConnectionIcon { id: net }
    Network.NetworkStatus { id: status }
    Sensors.Sensor { id: cpu; sensorId: "cpu/all/usage" }
    Sensors.Sensor { id: memory; sensorId: "memory/physical/usedPercent" }

    Row {
        spacing: 10
        Kirigami.Icon { width: 20; height: 20; source: net.connectionIcon; color: "#fff"; isMask: true }
        Text { text: status.connectivity === Network.NetworkStatus.Full || net.connectionIcon.indexOf("disconnected") < 0 && net.connectionIcon.indexOf("unavailable") < 0 ? "인터넷 연결됨" : "인터넷 연결 안 됨"; color: "#fff"; font.pixelSize: 14; anchors.verticalCenter: parent.verticalCenter }
        Battery { anchors.verticalCenter: parent.verticalCenter }
    }
    component Bar: Item {
        property string name
        property real value
        width: all.width; height: 30
        Text { text: name; color: "#fff"; font.pixelSize: 14 }
        Text { anchors.right: parent.right; text: Math.round(value) + "%"; color: "#c9c9c4"; font.pixelSize: 14 }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width; height: 5; radius: 3; color: "#3a3a3a"
            Rectangle { width: parent.width * Math.max(0, Math.min(1, value / 100)); height: 5; radius: 3; color: "#FF5B2E"; Behavior on width { NumberAnimation { duration: 300 } } }
        }
    }
    Bar { name: "CPU"; value: cpu.value ?? 0 }
    Bar { name: "메모리"; value: memory.value ?? 0 }
}
