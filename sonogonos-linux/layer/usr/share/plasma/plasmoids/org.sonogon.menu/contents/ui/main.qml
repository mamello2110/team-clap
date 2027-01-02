// 소노곤 메뉴: 작업 표시줄의 로고 단추와, 누르면 나오는 창(Full.qml).
// 앱 목록, 즐겨찾기, 검색은 KDE의 메뉴들이 함께 쓰는 kicker 모듈에서 받음
import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kitemmodels as KItemModels
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasma5support as Plasma5Support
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
        highlightNewlyInstalledApps: true
        onRefreshed: newApps.sourceModel = modelForRow(0)
        Component.onCompleted: {
            favoritesModel.initForClient(Plasmoid.configuration.favoritesClient || "org.sonogon.menu.favorites.instance-" + Plasmoid.id);
            if (!Plasmoid.configuration.favoritesReady) {
                if (favoritesModel.count < 1) favoritesModel.portOldFavorites(["sonogon-settings.desktop", "sonogon-market.desktop", "org.kde.dolphin.desktop", "org.kde.konsole.desktop", "preferred://browser", "org.kde.kate.desktop", "libreoffice-startcenter.desktop", "org.kde.plasma-systemmonitor.desktop"]);
                Plasmoid.configuration.favoritesReady = true;
            }
            refresh();
            newApps.sourceModel = modelForRow(0);
        }
    }
    Kicker.RunnerModel {
        id: runnerModel
        appletInterface: menu
        favoritesModel: rootModel.favoritesModel
        mergeResults: true
    }
    Kicker.ProcessRunner { id: processRunner }

    // 새로 설치된 앱: 설치한 지 얼마 안 됐고 아직 한 번도 열지 않은 것 (KDE가 알려 줌)
    KItemModels.KSortFilterProxyModel {
        id: newApps
        // openedApps가 바뀌면 이 함수가 새로 만들어져 다시 거름
        filterRowCallback: {
            const opened = Plasmoid.configuration.openedApps;
            return (row, parent) => {
                const m = newApps.sourceModel, at = m.index(row, 0, parent), role = name => m.KItemModels.KRoleNames.role(name);
                return m.data(at, role("isNewlyInstalled")) === true && !opened.includes(menu.bare(m.data(at, role("favoriteId"))));
            };
        }
        onRowsInserted: Qt.callLater(menu.listNew)
        onRowsRemoved: Qt.callLater(menu.listNew)
        onModelReset: Qt.callLater(menu.listNew)
        onLayoutChanged: Qt.callLater(menu.listNew)
    }
    property alias newApps: newApps
    property var newIds: []
    readonly property bool dot: newIds.some(id => !Plasmoid.configuration.seenApps.includes(id))       // 메뉴를 열어 보면 꺼짐
    function bare(id) { return String(id ?? "").replace(/^applications:/, ""); }
    function listNew() {
        const ids = [], role = newApps.KItemModels.KRoleNames.role("favoriteId");
        for (let i = 0; i < newApps.rowCount(); i++) ids.push(bare(newApps.data(newApps.index(i, 0), role)));
        newIds = ids;
        see();
    }
    function opened(id) {                            // 한 번 열면 더는 새로운 앱이 아님
        if (newIds.includes(bare(id))) Plasmoid.configuration.openedApps = [...Plasmoid.configuration.openedApps.slice(-50), bare(id)];
    }
    function see() { if (expanded && dot) Plasmoid.configuration.seenApps = newIds; }
    onExpandedChanged: see()

    // 와인으로 설치한 프로그램 지우기
    Plasma5Support.DataSource { id: shell; engine: "executable"; onNewData: source => disconnectSource(source) }
    function removeWindowsApps() { shell.connectSource("/usr/lib/sonogon/exe --remove"); }

    compactRepresentation: MouseArea {
        id: button
        readonly property real ratio: 82 / 48
        Layout.minimumWidth: menu.upright ? 0 : Math.round(height * ratio)
        Layout.maximumWidth: menu.upright ? Infinity : Layout.minimumWidth
        Layout.minimumHeight: menu.upright ? Math.round(width / ratio) : 0
        Layout.maximumHeight: menu.upright ? Layout.minimumHeight : Infinity
        hoverEnabled: true
        activeFocusOnTab: true
        Accessible.name: menu.dot ? "메뉴, 새로운 앱 있음" : "메뉴"
        Accessible.role: Accessible.Button
        property bool wasOpen: false
        onPressed: wasOpen = menu.expanded
        onClicked: menu.expanded = !wasOpen
        Image {
            anchors.fill: parent
            // 꾸미기에서 고른 색의 로고. 이름은 customize의 TINTS와 같음
            readonly property string tint: ({ "#2271d1": "-blue", "#7c52d0": "-purple", "#cf3a7c": "-pink", "#3b7f2c": "-green", "#5f6b76": "-gray" })[Kirigami.Theme.focusColor.toString()] ?? ""
            source: "file:///usr/share/sonogon/start" + tint + ".svg"
            sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio), Math.ceil(height * Screen.devicePixelRatio))
            fillMode: Image.PreserveAspectFit
            scale: button.pressed ? 0.9 : button.containsMouse ? 1.06 : 1
            Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
            Rectangle {                              // 새로운 앱이 있음
                readonly property real size: Math.max(8, Math.round(Math.min(button.width, button.height) * 0.24))
                anchors { right: parent.right; top: parent.top; margins: 1 }
                width: size; height: size; radius: size / 2
                visible: menu.dot
                color: "#FF2D2D"
                border { width: 1; color: "#fff" }
            }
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
