// 직접 적은 메모
import QtQuick

Text {
    property var options: ({})
    property var tone: ({ ink: "#fff", soft: "#a8a8a8", accent: "#FF8A68", track: "#3a3a3a" })          // 밝은 모드, 어두운 모드의 색 (SonogonFace.qml)
    property bool shown: text.length > 0
    text: options.note
    textFormat: Text.PlainText
    wrapMode: Text.Wrap
    maximumLineCount: 8
    elide: Text.ElideRight
    color: tone.ink
    font.pixelSize: 16
    lineHeight: 1.25
}
