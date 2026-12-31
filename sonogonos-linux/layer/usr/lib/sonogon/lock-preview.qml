// 설정의 잠금 화면 미리보기. 1920x1080으로 그려서 줄여 보여 줌. 시계와 위젯은 잠금 화면과 같은 파일
import QtQuick
import QtQuick.Effects

Rectangle {
    id: preview
    property string face: ""
    property string picture: ""
    property color plain: "#111111"
    signal placed(string what, real across, real down)
    readonly property bool software: GraphicsInfo.api === GraphicsInfo.Software
    color: "#111"
    clip: true
    Item {
        width: 1920; height: 1080
        scale: preview.width / width
        transformOrigin: Item.TopLeft
        Rectangle { anchors.fill: parent; color: preview.plain }
        Image {
            id: back
            anchors.fill: parent
            source: preview.picture
            sourceSize.width: 1280
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
        }
        MultiEffect { anchors.fill: parent; source: back; visible: !preview.software && (stage.item?.options.blur ?? false) && back.status === Image.Ready; blurEnabled: true; blurMax: 64; blur: 1; autoPaddingEnabled: false }
        Rectangle { anchors.fill: parent; color: "#000"; opacity: stage.item?.options.dim ?? 0 }
        Loader {
            id: stage
            anchors.fill: parent
            source: "file:///usr/share/plasma/shells/org.kde.plasma.desktop/contents/lockscreen/SonogonFace.qml"
            onLoaded: { item.still = true; item.editing = true; item.placed.connect(preview.placed); item.text = Qt.binding(() => preview.face); }
        }
    }
}
