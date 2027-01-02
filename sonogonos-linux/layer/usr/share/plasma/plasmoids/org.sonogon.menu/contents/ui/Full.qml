// 메뉴 창: 인사말, 검색, 분류, 앱, 전원
import QtQuick
import QtQuick.Controls.Basic as Basic
import QtQuick.Layouts
import org.kde.coreaddons as KCoreAddons
import org.kde.kirigami as Kirigami
import org.kde.kitemmodels as KItemModels
import org.kde.plasma.plasmoid
import org.kde.plasma.private.sessions

FocusScope {
    id: full
    property var owner                              // main.qml
    readonly property color accent: Kirigami.Theme.focusColor             // 꾸미기에서 고른 색
    readonly property color ink: Kirigami.Theme.textColor
    readonly property bool light: Kirigami.Theme.backgroundColor.hslLightness > 0.5
    readonly property color warm: light ? Qt.darker(accent, 1.2) : Qt.hsla(Math.max(0, accent.hslHue), accent.hslSaturation, 0.74, 1)          // 글자로 쓰는 색
    readonly property real gap: 16
    function shade(a) { return Qt.alpha(ink, a); }

    property int chosen: -1                          // -1은 즐겨찾기, -2는 새로운 앱, 나머지는 rootModel의 줄
    function isNew(model) { return owner.newIds.includes(owner.bare(model.favoriteId)); }
    readonly property int newCount: owner.newIds.length
    onNewCountChanged: if (newCount === 0 && chosen === -2) chosen = -1
    readonly property string query: (search.text + search.preeditText).trim()
    readonly property bool searching: query.length > 0
    readonly property var results: searching && owner.runnerModel.count > 0 ? owner.runnerModel.modelForRow(0) : null
    readonly property var view: searching ? list : grid

    Layout.preferredWidth: 620
    Layout.preferredHeight: Math.min(640, Screen.height - 124)       // 작은 화면에서 작업 표시줄을 덮지 않게
    Layout.minimumWidth: 480
    Layout.minimumHeight: 340

    Binding { target: full.owner.runnerModel; property: "query"; value: full.query }

    function close() { owner.expanded = false; }
    function start(model, row, id = "", argument = null) {
        const name = model && !id ? model.data(model.index(row, 0), model.KItemModels.KRoleNames.role("favoriteId")) : "";
        if (model && model.trigger(row, id, argument)) { close(); owner.opened(name); }
    }
    function leave(work) { close(); work(); }

    Connections {
        target: full.owner
        function onExpandedChanged() {
            if (full.owner.expanded) {
                now.time = new Date();
                full.fresh();
                enter.restart();
            }
        }
    }
    property var asked: null                         // 끄기 전에 묻는 말: { text, yes, glyph, work }
    function fresh() {
        asked = null;
        search.clear();
        chosen = -1;
        grid.currentIndex = -1;
        grid.positionViewAtBeginning();
        chips.positionViewAtBeginning();
        search.forceActiveFocus();
    }
    Component.onCompleted: search.forceActiveFocus()
    KCoreAddons.KUser { id: user }
    SessionManagement { id: session }
    QtObject { id: now; property date time: new Date() }

    // 배경화면의 물결 무늬. 창의 둥근 모서리에 맞춰 오려 냄
    Canvas {
        id: waves
        readonly property real pad: 6                // 창 가장자리까지의 여백 (art/frames.py)
        anchors { top: parent.top; right: parent.right; topMargin: -pad; rightMargin: -pad }
        width: 210; height: 210
        property color tint: full.accent
        onTintChanged: requestPaint()
        onPaint: {
            const c = getContext("2d"), r = 18;
            c.reset();
            c.beginPath();
            c.moveTo(0, 0); c.lineTo(width - r, 0); c.arcTo(width, 0, width, r, r); c.lineTo(width, height); c.lineTo(0, height); c.closePath();
            c.clip();
            for (const [size, a] of [[200, 0.10], [146, 0.18], [92, 0.42]]) {
                c.fillStyle = Qt.alpha(tint, a);
                c.beginPath(); c.arc(width, 0, size, 0, 2 * Math.PI); c.fill();
            }
        }
    }

    component Round: Basic.AbstractButton {
        id: round
        property bool strong: false
        property string glyph
        implicitHeight: 40
        implicitWidth: text && display !== Basic.AbstractButton.IconOnly ? row.implicitWidth + 28 : 40
        focusPolicy: Qt.TabFocus
        hoverEnabled: true
        Accessible.name: text
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        background: Rectangle {
            radius: height / 2
            color: round.strong ? Qt.darker(full.accent, round.down ? 1.25 : round.hovered ? 1.1 : 1) : full.shade(round.down ? 0.18 : round.hovered ? 0.12 : 0.06)
            border { width: round.visualFocus ? 2 : 0; color: round.strong ? full.ink : full.accent }
        }
        contentItem: Item {
            Row {
                id: row
                anchors.centerIn: parent
                spacing: 7
                Kirigami.Icon { width: 18; height: 18; source: round.glyph; color: round.strong ? "#fff" : full.ink; isMask: true; anchors.verticalCenter: parent.verticalCenter }
                Text { visible: round.display !== Basic.AbstractButton.IconOnly; text: round.text; color: round.strong ? "#fff" : full.ink; font.pixelSize: 14; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter }
            }
        }
    }

    ColumnLayout {
        id: page
        anchors { fill: parent; margins: full.gap }
        spacing: 14
        transform: Translate { id: rise }
        ParallelAnimation {
            id: enter
            NumberAnimation { target: page; property: "opacity"; from: 0; to: 1; duration: Kirigami.Units.longDuration }
            NumberAnimation { target: rise; property: "y"; from: 14; to: 0; duration: Kirigami.Units.longDuration * 1.4; easing.type: Easing.OutCubic }
        }

        // ------------------------------------------------------------ 인사말
        RowLayout {
            spacing: 12
            Kirigami.ShadowedImage {
                implicitWidth: 48; implicitHeight: 48
                radius: 24
                source: user.faceIconUrl + "#" + full.accent          // 색을 바꾸면 그림도 다시 읽음
                fillMode: Image.PreserveAspectCrop
                sourceSize: Qt.size(96, 96)
                color: full.shade(0.1)
            }
            ColumnLayout {
                spacing: 0
                Text {
                    readonly property int hour: now.time.getHours()
                    text: hour < 5 ? "늦은 밤이에요" : hour < 12 ? "좋은 아침이에요" : hour < 18 ? "좋은 오후예요" : "좋은 저녁이에요"
                    color: full.warm
                    font { pixelSize: 14; weight: Font.Medium }
                }
                Text {
                    Layout.maximumWidth: 320
                    text: user.fullName || user.loginName
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: full.ink
                    font { pixelSize: 24; weight: Font.Bold }
                }
            }
        }

        // ------------------------------------------------------------ 검색
        Basic.TextField {
            id: search
            Layout.fillWidth: true
            implicitHeight: 46
            leftPadding: 46; rightPadding: 44
            verticalAlignment: TextInput.AlignVCenter
            font.pixelSize: 15
            color: full.ink
            selectionColor: full.accent
            selectedTextColor: "#fff"
            placeholderText: "앱, 파일, 설정 찾기"
            placeholderTextColor: full.shade(0.62)
            Accessible.name: placeholderText
            focus: true
            background: Rectangle {
                radius: height / 2
                color: full.light ? "#ffffff" : "#2e2e2e"
                border { width: search.activeFocus ? 2 : 1; color: search.activeFocus ? full.accent : full.shade(0.15) }
            }
            Kirigami.Icon { x: 16; width: 18; height: 18; anchors.verticalCenter: parent.verticalCenter; source: "search"; color: full.ink; isMask: true }
            Round {
                anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
                implicitHeight: 34; implicitWidth: 34
                visible: search.text.length > 0
                display: Basic.AbstractButton.IconOnly
                text: "지우기"
                glyph: "edit-clear"
                onClicked: { search.clear(); search.forceActiveFocus(); }
            }
            onTextChanged: { list.picked = false; list.currentIndex = 0; list.positionViewAtBeginning(); }
            onAccepted: full.view.launch(full.searching ? Math.max(0, list.currentIndex) : grid.currentIndex)
            Keys.onPressed: event => {
                const v = full.view, empty = !full.searching;
                if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) list.picked = true;
                event.accepted = true;
                if (event.key === Qt.Key_Escape && search.text.length) search.clear();
                else if (event.key === Qt.Key_Escape) full.close();
                else if (event.key === Qt.Key_Down) { if (v.currentIndex < 0) v.currentIndex = 0; else empty ? grid.moveCurrentIndexDown() : list.incrementCurrentIndex(); }
                else if (event.key === Qt.Key_Up) empty ? grid.moveCurrentIndexUp() : list.decrementCurrentIndex();
                else if (event.key === Qt.Key_Right && empty && grid.currentIndex >= 0) grid.moveCurrentIndexRight();
                else if (event.key === Qt.Key_Left && empty && grid.currentIndex >= 0) grid.moveCurrentIndexLeft();
                else event.accepted = false;
            }
        }

        // ------------------------------------------------------------ 분류
        RowLayout {
            visible: !full.searching
            spacing: 6
            Chip { row: -1; text: "즐겨찾기" }
            Chip { row: -2; visible: full.newCount > 0; text: "새로운 앱 " + full.newCount; dot: true }
            ListView {
                id: chips
                Layout.fillWidth: true
                implicitHeight: 36
                orientation: ListView.Horizontal
                spacing: 6
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: full.owner.rootModel
                delegate: Chip { required property int index; required property var model; row: index; text: index === 0 ? "모든 앱" : model.display ?? "" }
                WheelHandler {
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    onWheel: event => chips.contentX = Math.max(chips.originX, Math.min(chips.originX + Math.max(0, chips.contentWidth - chips.width), chips.contentX - (event.angleDelta.y || event.angleDelta.x)))
                }
                // 오른쪽에 더 있으면 흐려지는 표시와 넘기기 단추
                Round {
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    visible: chips.contentWidth > chips.width && !chips.atXEnd
                    implicitHeight: 34; implicitWidth: 34
                    strong: true
                    display: Basic.AbstractButton.IconOnly
                    text: "분류 더 보기"
                    glyph: "go-next"
                    onClicked: { slide.to = Math.min(chips.originX + chips.contentWidth - chips.width, chips.contentX + chips.width * 0.7); slide.restart(); }
                }
                NumberAnimation { id: slide; target: chips; property: "contentX"; duration: 260; easing.type: Easing.OutCubic }
            }
        }
        component Chip: Basic.AbstractButton {
            id: chip
            property int row
            property bool dot: false
            readonly property bool on: full.chosen === row
            implicitHeight: 36
            implicitWidth: name.implicitWidth + 28
            focusPolicy: Qt.TabFocus
            hoverEnabled: true
            Accessible.name: text
            onClicked: { full.chosen = row; grid.currentIndex = -1; grid.positionViewAtBeginning(); }
            background: Rectangle {
                radius: height / 2
                color: chip.on ? full.accent : full.shade(chip.hovered ? 0.12 : 0.06)
                border { width: chip.visualFocus ? 2 : 0; color: chip.on ? full.ink : full.accent }
            }
            Dot { visible: chip.dot; anchors { right: parent.right; top: parent.top } }
            contentItem: Text { id: name; text: chip.text; color: chip.on ? "#fff" : full.ink; font { pixelSize: 14; weight: chip.on ? Font.Bold : Font.Medium } horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }

        component Dot: Rectangle { width: 11; height: 11; radius: 5.5; color: "#FF2D2D"; border { width: 1.5; color: full.light ? "#fff" : "#222" } }

        // ------------------------------------------------------------ 앱
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            GridView {
                id: grid
                anchors.fill: parent
                visible: !full.searching
                clip: true
                readonly property int columns: Math.max(3, Math.floor(width / 112))
                cellWidth: Math.floor(width / columns)
                cellHeight: 108
                boundsBehavior: Flickable.StopAtBounds
                currentIndex: -1
                model: full.chosen === -2 ? full.owner.newApps : full.chosen < 0 ? full.owner.rootModel.favoritesModel : full.owner.rootModel.modelForRow(full.chosen)
                function launch(row) { if (row >= 0) { const at = real(row); full.start(at[0], at[1]); } }
                // '새로운 앱'은 모든 앱에서 거른 목록이므로, 실행은 원래 목록의 줄로 함
                function real(row) { return full.chosen === -2 ? [model.sourceModel, model.mapToSource(model.index(row, 0)).row] : [model, row]; }
                Basic.ScrollBar.vertical: Bar { }
                move: Transition { NumberAnimation { properties: "x,y"; duration: 180; easing.type: Easing.OutCubic } }
                displaced: Transition { NumberAnimation { properties: "x,y"; duration: 180; easing.type: Easing.OutCubic } }
                delegate: Item {
                    id: tile
                    required property int index
                    required property var model
                    readonly property bool fresh: full.isNew(model)
                    width: grid.cellWidth
                    height: grid.cellHeight
                    Accessible.role: Accessible.Button
                    Accessible.name: (model.display ?? "") + (fresh ? ", 새로운 앱" : "")
                    Accessible.onPressAction: grid.launch(index)
                    Rectangle {
                        anchors { fill: parent; margins: 3 }
                        radius: 16
                        color: area.pressed ? Qt.alpha(full.accent, 0.22) : area.containsMouse || tile.GridView.isCurrentItem ? full.shade(0.08) : "transparent"
                        border { width: tile.GridView.isCurrentItem ? 2 : 0; color: full.accent }
                    }
                    Kirigami.Icon {
                        id: picture
                        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 14 }
                        width: 48; height: 48
                        source: tile.model.decoration
                        animated: false
                        scale: area.pressed ? 0.9 : 1
                        Behavior on scale { NumberAnimation { duration: 110 } }
                    }
                    Dot { visible: tile.fresh; x: picture.x + picture.width - 7; y: picture.y - 3 }
                    Text {
                        anchors { top: title.bottom; horizontalCenter: parent.horizontalCenter }
                        visible: tile.fresh
                        text: "새로운 앱"
                        color: full.warm
                        font { pixelSize: 12; weight: Font.Bold }
                    }
                    Text {
                        id: title
                        anchors { left: parent.left; right: parent.right; top: picture.bottom; topMargin: 6; leftMargin: 8; rightMargin: 8 }
                        text: tile.model.display ?? ""
                        textFormat: Text.PlainText
                        color: full.ink
                        font.pixelSize: 13
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        maximumLineCount: tile.fresh ? 1 : 2
                        lineHeight: 0.95
                        elide: Text.ElideRight
                    }
                    // 끌어서 순서를 바꾸거나 작업 표시줄, 바탕화면에 놓기
                    property bool favorite: full.chosen === -1
                    Drag.dragType: Drag.Automatic
                    Drag.supportedActions: Qt.CopyAction | Qt.LinkAction
                    Drag.mimeData: ({ "text/uri-list": String(tile.model.url ?? "") + "\r\n" })
                    Drag.hotSpot: Qt.point(24, 24)
                    DragHandler {
                        id: pull
                        target: null
                        acceptedDevices: PointerDevice.Mouse | PointerDevice.Stylus
                        onActiveChanged: if (active) picture.grabToImage(shot => { tile.Drag.imageSource = shot.url; tile.Drag.active = pull.active; }); else tile.Drag.active = false
                    }
                    DropArea {
                        anchors.fill: parent
                        enabled: tile.favorite
                        onEntered: drag => {
                            const from = drag.source;
                            if (from && from.favorite && from !== tile && from.index !== tile.index) grid.model.moveRow(from.index, tile.index);
                        }
                    }
                    MouseArea {
                        id: area
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: event => event.button === Qt.RightButton ? options.show(tile, ...grid.real(tile.index), tile.model, event.x, event.y) : grid.launch(tile.index)
                    }
                }
            }
            Text {
                anchors.centerIn: parent
                visible: !full.searching && grid.count === 0
                text: full.chosen === -1 ? "앱을 오른쪽 버튼으로 눌러 즐겨찾기에 넣어 보세요" : "앱이 없습니다"
                color: full.shade(0.65)
                font.pixelSize: 14
            }

            ListView {
                id: list
                anchors.fill: parent
                visible: full.searching
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: full.results
                highlightMoveDuration: 0
                function launch(row) { if (count > 0) full.start(model, Math.min(row, count - 1)); }
                // 결과가 늦게 위에 끼어들어도, 화살표로 고르기 전에는 언제나 맨 위가 선택됨
                property bool picked: false
                function first() { if (!picked && count > 0) { currentIndex = 0; positionViewAtBeginning(); } }
                onCountChanged: Qt.callLater(first)
                onCurrentIndexChanged: if (!picked && currentIndex !== 0) Qt.callLater(first)
                Basic.ScrollBar.vertical: Bar { }
                section.property: "group"
                section.delegate: Text {
                    required property string section
                    leftPadding: 12; topPadding: 8; bottomPadding: 4
                    text: section
                    color: full.warm
                    font { pixelSize: 13; weight: Font.Bold }
                }
                delegate: Item {
                    id: found
                    required property int index
                    required property var model
                    readonly property bool fresh: full.isNew(model)
                    width: list.width
                    height: 56
                    Accessible.role: Accessible.Button
                    Accessible.name: model.display ?? ""
                    Accessible.onPressAction: list.launch(index)
                    Rectangle {
                        anchors { fill: parent; topMargin: 2; bottomMargin: 2 }
                        radius: 14
                        color: hover.pressed ? Qt.alpha(full.accent, 0.22) : found.ListView.isCurrentItem ? Qt.alpha(full.accent, 0.14) : hover.containsMouse ? full.shade(0.07) : "transparent"
                    }
                    Kirigami.Icon { id: small; x: 12; anchors.verticalCenter: parent.verticalCenter; width: 32; height: 32; source: found.model.decoration }
                    Row {
                        id: badge
                        anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
                        visible: found.fresh
                        spacing: 6
                        Dot { anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "새로운 앱"; color: full.warm; font { pixelSize: 13; weight: Font.Bold } }
                    }
                    Column {
                        anchors { left: small.right; leftMargin: 12; right: found.fresh ? badge.left : parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                        Text { width: parent.width; text: found.model.display ?? ""; textFormat: Text.PlainText; elide: Text.ElideRight; color: full.ink; font { pixelSize: 15; weight: Font.Medium } }
                        Text { width: parent.width; visible: text.length > 0; text: found.model.description ?? ""; textFormat: Text.PlainText; elide: Text.ElideMiddle; color: full.shade(0.65); font.pixelSize: 12 }
                    }
                    MouseArea {
                        id: hover
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: event => event.button === Qt.RightButton ? options.show(found, list.model, found.index, found.model, event.x, event.y) : list.launch(found.index)
                    }
                }
            }
            Text {
                anchors.centerIn: parent
                visible: full.searching && list.count === 0
                text: "찾는 것이 없습니다"
                color: full.shade(0.65)
                font.pixelSize: 14
            }
        }
        component Bar: Basic.ScrollBar {
            id: bar
            width: 8
            contentItem: Rectangle { radius: 4; color: full.shade(bar.pressed ? 0.5 : 0.28); opacity: bar.size < 1 && (bar.active || bar.hovered) ? 1 : 0; Behavior on opacity { NumberAnimation { duration: 160 } } }
        }

        // ------------------------------------------------------------ 전원
        // 끄기 전의 확인을 이 자리에서 함. KDE의 확인 창은 느린 컴퓨터에서 3초 안에 뜨지 못하면 스스로 닫혀 아무 일도 일어나지 않음
        RowLayout {
            Layout.fillWidth: true
            visible: !full.asked
            spacing: 8
            Round { text: "잠금"; glyph: "system-lock-screen"; onClicked: full.leave(() => session.lock()) }
            Round { visible: session.canLogout; text: "로그아웃"; glyph: "application-exit"; onClicked: full.asked = { text: "로그아웃할까요?", yes: "로그아웃", glyph: glyph, work: () => session.requestLogout(SessionManagement.ConfirmationMode.Skip) } }
            Round { visible: session.canSwitchUser; display: Basic.AbstractButton.IconOnly; text: "사용자 전환"; glyph: "system-switch-user"; onClicked: full.leave(() => session.switchUser()); Basic.ToolTip.visible: hovered; Basic.ToolTip.delay: 500; Basic.ToolTip.text: text }
            Item { Layout.fillWidth: true }
            Round { visible: session.canSuspend; text: "절전"; glyph: "system-suspend"; onClicked: full.leave(() => session.suspend()) }
            Round { visible: session.canReboot; text: "다시 시작"; glyph: "system-reboot"; onClicked: full.asked = { text: "다시 시작할까요?", yes: "다시 시작", glyph: glyph, work: () => session.requestReboot(SessionManagement.ConfirmationMode.Skip) } }
            Round { visible: session.canShutdown; strong: true; text: "끄기"; glyph: "system-shutdown"; onClicked: full.asked = { text: "컴퓨터를 끌까요?", yes: "끄기", glyph: glyph, work: () => session.requestShutdown(SessionManagement.ConfirmationMode.Skip) } }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: full.asked !== null
            spacing: 8
            onVisibleChanged: if (visible) yes.forceActiveFocus(Qt.TabFocusReason); else search.forceActiveFocus()
            Keys.onEscapePressed: full.asked = null
            Text { Layout.fillWidth: true; Layout.leftMargin: 6; text: full.asked?.text ?? ""; color: full.ink; elide: Text.ElideRight; font { pixelSize: 16; weight: Font.Bold } }
            Round { text: "취소"; glyph: "dialog-cancel"; onClicked: full.asked = null }
            Round { id: yes; strong: true; text: full.asked?.yes ?? ""; glyph: full.asked?.glyph ?? ""; onClicked: { const work = full.asked.work; full.leave(work); } }
        }
    }

    Options { id: options; home: full }
}
