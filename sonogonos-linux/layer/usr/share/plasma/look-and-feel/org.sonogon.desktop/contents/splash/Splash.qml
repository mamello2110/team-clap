import QtQuick

// 부팅 화면(Plymouth)과 똑같은 검은 화면: 글자와 진행 막대만
Rectangle {
    id: root
    color: "black"
    property int stage
    readonly property real k: Math.max(1, Math.round(height / 1080 * 2) / 2)

    Image {
        id: name
        source: "images/name.png"
        width: implicitWidth * root.k * 0.8
        height: implicitHeight * root.k * 0.8
        x: Math.round((root.width - width) / 2)
        y: Math.round(root.height * 0.46 - height / 2)
    }
    Image {
        source: "images/track.png"
        width: 240 * root.k; height: 4 * root.k
        x: Math.round((root.width - width) / 2)
        y: Math.round(root.height * 0.60)
    }
    Item {
        x: Math.round((root.width - 240 * root.k) / 2)
        y: Math.round(root.height * 0.60)
        width: 240 * root.k * Math.min(1, 0.7 + root.stage * 0.05); height: 4 * root.k
        clip: true
        Behavior on width { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
        Image { source: "images/fill.png"; width: 240 * root.k; height: 4 * root.k }
    }
}
