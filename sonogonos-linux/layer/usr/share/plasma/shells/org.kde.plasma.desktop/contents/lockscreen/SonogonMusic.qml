// 재생 중인 음악이 있을 때만 나옴 (원래 잠금 화면의 음악 조절 칸)
import QtQuick

Item {
    readonly property bool shown: controls.item !== null && controls.item.visible && controls.item.implicitHeight > 0
    implicitHeight: controls.item ? controls.item.implicitHeight : 0
    Loader { id: controls; width: parent.width; source: "MediaControls.qml" }
}
