// 기념일까지 남은 날
import QtQuick

Item {
    id: dday
    property var options: ({})
    property var tone: ({ ink: "#fff", soft: "#a8a8a8", accent: "#FF8A68", track: "#3a3a3a" })          // 밝은 모드, 어두운 모드의 색 (SonogonFace.qml)
    property date today: new Date()
    readonly property var goal: /^(\d{4})-(\d\d)-(\d\d)$/.exec(options.ddayDate ?? "")
    readonly property int days: goal ? Math.round((Date.UTC(goal[1], goal[2] - 1, goal[3]) - Date.UTC(today.getFullYear(), today.getMonth(), today.getDate())) / 86400000) : 0
    property bool shown: goal !== null
    implicitHeight: 46
    Timer { interval: 60000; running: true; repeat: true; onTriggered: dday.today = new Date() }
    Column {
        anchors { left: parent.left; right: count.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
        spacing: 2
        Text { width: parent.width; text: dday.options.ddayName || "기념일"; textFormat: Text.PlainText; elide: Text.ElideRight; color: dday.tone.ink; font.pixelSize: 17; font.weight: Font.Bold }
        Text { text: dday.goal ? Number(dday.goal[1]) + "년 " + Number(dday.goal[2]) + "월 " + Number(dday.goal[3]) + "일" : ""; color: dday.tone.soft; font.pixelSize: 13 }
    }
    Text {
        id: count
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        text: dday.days === 0 ? "D-Day" : dday.days > 0 ? "D-" + dday.days : "D+" + (-dday.days)
        color: dday.tone.accent
        font.pixelSize: 30
        font.weight: Font.Bold
    }
}
