// 직접 적은 메모
import QtQuick

Text {
    property var options: ({})
    property bool shown: text.length > 0
    text: options.note
    textFormat: Text.PlainText
    wrapMode: Text.Wrap
    maximumLineCount: 8
    elide: Text.ElideRight
    color: "#fff"
    font.pixelSize: 16
    lineHeight: 1.25
}
