// 소노곤 메뉴: 작업 표시줄의 로고 단추와, 누르면 나오는 창(Full.qml).
// 앱 목록, 즐겨찾기, 검색은 KDE의 메뉴들이 함께 쓰는 kicker 모듈에서 받음
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.kde.plasma.private.kicker as Kicker

PlasmoidItem {
    id: menu

    readonly property bool upright: Plasmoid.formFactor === PlasmaCore.Types.Vertical
    property alias rootModel: rootModel
    property alias runnerModel: runnerModel
    property alias processRunner: processRunner

    switchWidth: 0
    switchHeight: 0
    preferredRepresentation: compactRepresentation
    hideOnWindowDeactivate: true
    toolTipMainText: "메뉴"
    toolTipSubText: ""
    Plasmoid.icon: "sonogon"

    Kicker.RootModel {
        id: rootModel
        autoPopulate: false
        appletInterface: menu
        flat: true
        sorted: true
        showSeparators: false
        showTopLevelItems: false
        showAllApps: true
        showAllAppsCategorized: false
        showRecentApps: false
        showRecentDocs: false
        showPowerSession: false
        showFavoritesPlaceholder: false
        Component.onCompleted: {
            favoritesModel.initForClient(Plasmoid.configuration.favoritesClient || "org.sonogon.menu.favorites.instance-" + Plasmoid.id);
            if (!Plasmoid.configuration.favoritesReady) {
                if (favoritesModel.count < 1) favoritesModel.portOldFavorites(["sonogon-settings.desktop", "sonogon-market.desktop", "org.kde.dolphin.desktop", "org.kde.konsole.desktop", "preferred://browser", "org.kde.kate.desktop", "libreoffice-startcenter.desktop", "org.kde.plasma-systemmonitor.desktop"]);
                Plasmoid.configuration.favoritesReady = true;
            }
            refresh();
        }
    }
    Kicker.RunnerModel {
        id: runnerModel
        appletInterface: menu
        favoritesModel: rootModel.favoritesModel
        mergeResults: true
    }
    Kicker.ProcessRunner { id: processRunner }

    compactRepresentation: MouseArea {
        id: button
        readonly property real ratio: 82 / 48
        Layout.minimumWidth: menu.upright ? 0 : Math.round(height * ratio)
        Layout.maximumWidth: menu.upright ? Infinity : Layout.minimumWidth
        Layout.minimumHeight: menu.upright ? Math.round(width / ratio) : 0
        Layout.maximumHeight: menu.upright ? Layout.minimumHeight : Infinity
        hoverEnabled: true
        activeFocusOnTab: true
        Accessible.name: "메뉴"
        Accessible.role: Accessible.Button
        property bool wasOpen: false
        onPressed: wasOpen = menu.expanded
        onClicked: menu.expanded = !wasOpen
        Image {
            anchors.fill: parent
            source: "file:///usr/share/sonogon/start.svg"
            sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio), Math.ceil(height * Screen.devicePixelRatio))
            fillMode: Image.PreserveAspectFit
            scale: button.pressed ? 0.9 : button.containsMouse ? 1.06 : 1
            Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
        }
    }
    fullRepresentation: Full { owner: menu }

    Plasmoid.contextualActions: [
        PlasmaCore.Action {
            text: "메뉴 항목 편집…"
            icon.name: "kmenuedit"
            visible: Plasmoid.immutability !== PlasmaCore.Types.SystemImmutable
            onTriggered: processRunner.runMenuEditor()
        }
    ]
}
