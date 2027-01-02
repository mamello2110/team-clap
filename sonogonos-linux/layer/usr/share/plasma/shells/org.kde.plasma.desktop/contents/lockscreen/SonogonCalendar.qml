// 이번 달 달력
import QtQuick

Column {
    id: month
    property bool shown: true
    property var tone: ({ ink: "#fff", soft: "#a8a8a8", accent: "#FF8A68", track: "#3a3a3a" })          // 밝은 모드, 어두운 모드의 색 (SonogonFace.qml)
    property date today: new Date()
    readonly property int blank: new Date(today.getFullYear(), today.getMonth(), 1).getDay()
    readonly property int days: new Date(today.getFullYear(), today.getMonth() + 1, 0).getDate()
    readonly property real cell: width / 7
    spacing: 8
    Timer { interval: 60000; running: true; repeat: true; onTriggered: month.today = new Date() }

    Text { text: (month.today.getMonth() + 1) + "월"; color: month.tone.ink; font.pixelSize: 18; font.weight: Font.Bold }
    Grid {
        columns: 7
        Repeater {
            model: ["일", "월", "화", "수", "목", "금", "토"]
            Text { required property string modelData; width: month.cell; height: 24; horizontalAlignment: Text.AlignHCenter; text: modelData; color: month.tone.soft; font.pixelSize: 13 }
        }
        Repeater {
            model: month.blank + month.days
            Item {
                required property int index
                readonly property int day: index - month.blank + 1
                readonly property bool now: day === month.today.getDate()
                width: month.cell; height: 28
                Rectangle { anchors.centerIn: parent; width: 28; height: 28; radius: 14; color: month.tone.point ?? "#E85022"; visible: parent.now }
                Text { anchors.centerIn: parent; text: parent.day > 0 ? parent.day : ""; color: parent.now ? "#fff" : parent.index % 7 ? month.tone.ink : month.tone.accent; font.pixelSize: 14; font.weight: parent.now ? Font.Bold : Font.Normal }
            }
        }
    }
}
