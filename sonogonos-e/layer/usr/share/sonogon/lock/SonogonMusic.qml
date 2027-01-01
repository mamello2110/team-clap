// 재생 중인 음악이 있을 때만 나옴
import QtQuick
import QtQuick.Controls.Basic as Basic

Column {
    id: music
    readonly property bool shown: host.song !== ""
    property var tone: ({ ink: "#fff", soft: "#a8a8a8", accent: "#5FD9B5", track: "#33413C" })
    spacing: 4
    Text { width: parent.width; text: host.song; textFormat: Text.PlainText; elide: Text.ElideRight; color: music.tone.ink; font { pixelSize: 16; weight: Font.Bold } }
    Text { width: parent.width; text: host.singer; textFormat: Text.PlainText; elide: Text.ElideRight; color: music.tone.soft; font.pixelSize: 14; visible: text !== "" }
    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 14
        component Key: Basic.AbstractButton {
            property string glyph
            property string act
            width: 40; height: 40
            focusPolicy: Qt.NoFocus
            background: Rectangle { radius: 20; color: music.tone.track; opacity: parent.down ? 1 : parent.hovered ? 0.8 : 0.5 }
            contentItem: Glyph { name: parent.glyph; ink: music.tone.ink }
            onClicked: host.music(act)
        }
        Key { glyph: "previous"; act: "Previous"; Accessible.name: "이전 곡" }
        Key { glyph: host.playing ? "pause" : "play"; act: "PlayPause"; Accessible.name: host.playing ? "멈춤" : "재생" }
        Key { glyph: "next"; act: "Next"; Accessible.name: "다음 곡" }
    }
}
