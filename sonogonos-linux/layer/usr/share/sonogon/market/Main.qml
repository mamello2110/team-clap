// 소노곤 마켓의 화면. 자료와 설치는 /usr/lib/sonogon/market이 맡음.
import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1080; height: 720
    minimumWidth: 760; minimumHeight: 520
    visible: true
    title: "소노곤 마켓"
    color: ground

    SystemPalette { id: sys }
    readonly property bool dark: sys.window.hslLightness < 0.5
    readonly property color ground: dark ? "#121212" : "#F6F5F3"
    readonly property color side: dark ? "#191919" : "#FFFFFF"
    readonly property color sheet: dark ? "#1E1E1E" : "#FFFFFF"
    readonly property color hover: dark ? "#292929" : "#F0EDEA"
    readonly property color ink: dark ? "#F5F5F5" : "#171717"
    readonly property color soft: dark ? "#A5A5A5" : "#666666"
    readonly property color line: dark ? "#2C2C2C" : "#E6E2DE"
    readonly property color point: pointColor                  // 꾸미기에서 고른 색
    readonly property color tone: dark ? Qt.hsla(Math.max(0, point.hslHue), point.hslSaturation, 0.72, 1) : Qt.darker(point, 1.2)         // 글자로 쓰는 색

    property string page: "home"       // home, kind, search, mine, detail
    property string section: ""        // kind일 때의 분류
    property string asked: ""          // search일 때의 말
    property string shown: ""          // detail일 때의 앱
    property var back: ({ page: "home", section: "" })
    property int turn: 0               // 목록이나 상태가 바뀔 때마다 올라감 (다시 읽게 함)
    property int beat: 0

    function go(where, what) {
        if (where !== "search") { box.text = ""; }
        page = where; section = where === "kind" ? what : "";
        fade.restart();
    }
    function look(id) {
        if (page !== "detail") back = { page: page, section: section };
        shown = id; page = "detail"; fade.restart();
    }
    function leave() {
        page = back.page; section = back.section; fade.restart();
    }

    Connections {
        target: market
        function onListed() { win.turn++; }
        function onChanged() { win.beat++; }
        function onSaid(text) { toast.text = text; toast.showing = true; hush.restart(); }
        function onRaised() { win.show(); win.raise(); win.requestActivate(); }
    }
    onClosing: close => {
        if (market.working() && !sure.agreed) { close.accepted = false; sure.ask("quit", "", "설치가 아직 끝나지 않았습니다. 닫으면 멈춥니다.", "닫기"); }
    }

    // ------------------------------------------------ 부품

    component Label: Text {
        color: win.ink
        font.pixelSize: 14
        textFormat: Text.PlainText
    }

    component Icon: Item {
        id: ic
        property string from: ""
        property string word: ""
        Rectangle {
            anchors.fill: parent
            radius: width * 0.22
            visible: pic.status !== Image.Ready
            color: win.hover
            Label { anchors.centerIn: parent; text: ic.word.charAt(0).toUpperCase(); font.pixelSize: ic.width * 0.42; font.bold: true; color: win.tone }
        }
        Image {
            id: pic
            anchors.fill: parent
            source: ic.from
            asynchronous: true
            fillMode: Image.PreserveAspectFit
            sourceSize: Qt.size(128, 128)
            mipmap: true
            opacity: status === Image.Ready ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 180 } }
        }
    }

    component Push: Rectangle {
        id: push
        property string text: ""
        property bool strong: false
        signal clicked()
        implicitWidth: caption.implicitWidth + 32
        implicitHeight: 34
        radius: height / 2
        color: strong ? (tap.pressed ? Qt.darker(win.point, 1.15) : area.hovered ? Qt.lighter(win.point, 1.08) : win.point) : (area.hovered ? win.line : win.hover)
        scale: tap.pressed ? 0.95 : 1
        activeFocusOnTab: true
        border { width: activeFocus ? 2 : 0; color: win.ink }
        Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
        Behavior on color { ColorAnimation { duration: 120 } }
        Label { id: caption; anchors.centerIn: parent; text: push.text; font { pixelSize: 13; bold: true } color: push.strong ? "#fff" : win.ink }
        HoverHandler { id: area; cursorShape: Qt.PointingHandCursor }
        TapHandler { id: tap; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: push.clicked() }
        Keys.onReturnPressed: clicked()
        Keys.onSpacePressed: clicked()
        Accessible.role: Accessible.Button
        Accessible.name: text
        Accessible.onPressAction: clicked()
    }

    // 받기 → 진행률 → 열기
    component Action: Item {
        id: act
        property string app: ""
        property bool big: false
        readonly property var now: { win.beat; return market.state(app); }
        readonly property bool working: now.now === "work" || now.now === "wait"
        implicitWidth: big ? 150 : 82
        implicitHeight: big ? 42 : 34
        Push {
            anchors.fill: parent
            visible: !act.working
            text: act.now.now === "open" ? "열기" : act.big ? "설치하기" : "받기"
            strong: act.now.now !== "open" || act.big
            onClicked: act.now.now === "open" ? market.open(act.app) : market.install(act.app)
        }
        Rectangle {
            anchors.fill: parent
            visible: act.working
            radius: height / 2
            color: win.hover
            clip: true
            Rectangle {
                height: parent.height; radius: parent.radius
                width: Math.max(parent.height, parent.width * act.now.progress)
                visible: act.now.now === "work"
                color: win.point
                Behavior on width { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
            }
            Label {
                anchors.centerIn: parent
                font { pixelSize: 13; bold: true }
                color: act.now.progress > 0.55 ? "#fff" : win.ink
                text: stopper.hovered && act.now.what === "install" ? "취소"
                    : act.now.now === "wait" ? "준비 중" : Math.round(act.now.progress * 100) + "%"
            }
            HoverHandler { id: stopper }
            TapHandler { onTapped: market.cancel(act.app) }
        }
    }

    component Badge: Rectangle {
        width: 15; height: 15; radius: 7.5; color: win.point
        Text { anchors.centerIn: parent; text: "✓"; color: "#fff"; font { pixelSize: 10; bold: true } }
        HoverHandler { id: over }
        ToolTip.visible: over.hovered; ToolTip.delay: 400; ToolTip.text: "만든 곳이 직접 올린 앱으로 확인됨"
    }

    component Card: Rectangle {
        id: card
        property var app
        property bool manage: false
        height: 92
        radius: 16
        color: point.hovered ? win.hover : win.sheet
        border { width: 1; color: activeFocus ? win.point : win.line }
        activeFocusOnTab: true
        Behavior on color { ColorAnimation { duration: 120 } }
        HoverHandler { id: point; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: win.look(card.app.id) }
        Keys.onReturnPressed: win.look(app.id)
        Accessible.role: Accessible.Button
        Accessible.name: app.name
        RowLayout {
            anchors { fill: parent; leftMargin: 14; rightMargin: 14 }
            spacing: 14
            Icon { Layout.preferredWidth: 56; Layout.preferredHeight: 56; from: card.app.icon; word: card.app.name }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                RowLayout {
                    spacing: 6
                    Label { text: card.app.name; font { pixelSize: 15; bold: true } elide: Text.ElideRight; Layout.fillWidth: true; Layout.maximumWidth: implicitWidth + 1 }
                    Badge { visible: card.app.verified }
                    Item { Layout.fillWidth: true }
                }
                Label {
                    Layout.fillWidth: true
                    text: card.manage && card.app.update ? "새 버전이 있습니다" : card.app.summary
                    color: card.manage && card.app.update ? win.tone : win.soft
                    font.pixelSize: 13; elide: Text.ElideRight; wrapMode: Text.Wrap; maximumLineCount: 2
                }
            }
            Push { visible: card.manage; text: "삭제"; onClicked: sure.ask("remove", card.app.id, "'" + card.app.name + "' 앱을 지울까요? 앱에서 만든 자료는 남습니다.", "삭제") }
            Action { app: card.app.id }
        }
    }

    component Notice: ColumnLayout {
        id: note
        property string head: ""
        property string body: ""
        spacing: 8
        Label { text: note.head; font { pixelSize: 20; bold: true } Layout.alignment: Qt.AlignHCenter }
        Label { text: note.body; color: win.soft; Layout.alignment: Qt.AlignHCenter; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; Layout.maximumWidth: 440; lineHeight: 1.3 }
    }

    // ------------------------------------------------ 왼쪽

    Rectangle {
        id: rail
        width: 196; height: parent.height
        color: win.side
        Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: win.line }
        ColumnLayout {
            anchors { fill: parent; margins: 12; topMargin: 20 }
            spacing: 3
            Row {
                Layout.bottomMargin: 16; Layout.leftMargin: 8
                spacing: 8
                Label { text: "소노곤 마켓"; font { pixelSize: 18; bold: true } }
                Rectangle { width: 20; height: 20; radius: 5; color: win.ink; anchors.verticalCenter: parent.verticalCenter; Label { anchors.centerIn: parent; text: "S"; color: win.side; font { pixelSize: 13; bold: true } } }
            }
            Repeater {
                model: ["추천", ...market.kinds, "", "내 앱"]
                Item {
                    id: tab
                    required property string modelData
                    readonly property bool here: modelData === "추천" ? win.page === "home" : modelData === "내 앱" ? win.page === "mine" : win.page === "kind" && win.section === modelData
                    Layout.fillWidth: true
                    Layout.fillHeight: modelData === ""
                    Layout.preferredHeight: 38
                    activeFocusOnTab: modelData !== ""
                    function pressed() { modelData === "추천" ? win.go("home") : modelData === "내 앱" ? win.go("mine") : win.go("kind", modelData); }
                    Keys.onReturnPressed: pressed()
                    Accessible.role: Accessible.PageTab
                    Accessible.name: modelData
                    Rectangle {
                        anchors.fill: parent
                        visible: tab.modelData !== ""
                        radius: 10
                        color: tab.here || lit.hovered ? win.hover : "transparent"
                        border { width: tab.activeFocus ? 1 : 0; color: win.point }
                        Rectangle { width: 4; height: tab.here ? 18 : 0; radius: 2; color: win.point; anchors.verticalCenter: parent.verticalCenter; Behavior on height { NumberAnimation { duration: 200; easing.type: Easing.OutBack } } }
                        Label { x: 16; anchors.verticalCenter: parent.verticalCenter; text: tab.modelData; font.bold: tab.here; color: tab.here ? win.ink : win.soft }
                        Rectangle {
                            readonly property int count: market.updates
                            visible: tab.modelData === "내 앱" && count > 0
                            anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                            width: Math.max(20, amount.implicitWidth + 10); height: 20; radius: 10; color: win.point
                            Label { id: amount; anchors.centerIn: parent; text: parent.count; color: "#fff"; font { pixelSize: 11; bold: true } }
                        }
                        HoverHandler { id: lit; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: tab.pressed() }
                    }
                }
            }
        }
    }

    // ------------------------------------------------ 오른쪽

    Item {
        id: main
        anchors { left: rail.right; right: parent.right; top: parent.top; bottom: parent.bottom }
        readonly property int pad: 28
        readonly property int columns: width > 1180 ? 3 : width > 620 ? 2 : 1

        TextField {
            id: box
            anchors { top: parent.top; left: parent.left; right: parent.right; margins: main.pad; topMargin: 18 }
            height: 42
            leftPadding: 18; rightPadding: 18
            placeholderText: "앱 이름이나 하고 싶은 일을 검색하세요"
            placeholderTextColor: win.soft
            color: win.ink
            font.pixelSize: 14
            verticalAlignment: TextInput.AlignVCenter
            selectByMouse: true
            selectionColor: win.point
            background: Rectangle { radius: 21; color: win.sheet; border { width: box.activeFocus ? 2 : 1; color: box.activeFocus ? win.point : win.line } }
            onTextEdited: typing.restart()
            onAccepted: { typing.stop(); find(); }
            Keys.onEscapePressed: win.go("home")
            function find() {
                win.asked = text.trim();
                if (win.asked) { if (win.page !== "search") fade.restart(); win.page = "search"; } else win.go("home");
            }
            Timer { id: typing; interval: 220; onTriggered: box.find() }
        }

        Item {
            id: stage
            anchors { top: box.bottom; topMargin: 14; left: parent.left; right: parent.right; bottom: parent.bottom }
            NumberAnimation on opacity { id: fade; from: 0; to: 1; duration: 220; easing.type: Easing.OutCubic }
            transform: Translate { y: (1 - stage.opacity) * 14 }

            Notice {
                anchors.centerIn: parent
                visible: market.loading && win.page !== "mine"
                head: "앱 목록을 받는 중입니다"
                body: "처음 한 번만 잠깐 걸립니다."
            }
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 18
                visible: market.trouble !== "" && win.page !== "mine"
                Notice { head: "연결하지 못했습니다"; body: market.trouble }
                Push { text: "다시 해 보기"; strong: true; Layout.alignment: Qt.AlignHCenter; onClicked: market.retry() }
            }

            // 추천
            Flickable {
                id: home
                anchors.fill: parent
                visible: win.page === "home" && !market.loading && market.trouble === ""
                contentHeight: shelf.height + 40
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                Column {
                    id: shelf
                    x: main.pad; width: parent.width - main.pad * 2
                    spacing: 26

                    Rectangle {
                        id: stand
                        width: parent.width; height: 210; radius: 24
                        readonly property var apps: { win.turn; return market.heroes(); }
                        property int at: 0
                        readonly property var app: apps.length ? apps[at % apps.length] : null
                        visible: app !== null
                        clip: true
                        gradient: Gradient { orientation: Gradient.Horizontal; GradientStop { position: 0; color: "#1B1B1B" } GradientStop { position: 1; color: Qt.darker(win.point, 4) } }
                        // 배경화면의 둥근 무늬
                        Repeater {
                            model: [[300, Qt.darker(win.point, 2.6)], [215, Qt.darker(win.point, 1.45)], [130, Qt.lighter(win.point, 1.1)]]
                            Rectangle { required property var modelData; width: modelData[0] * 2; height: width; radius: width / 2; color: modelData[1]; x: stand.width - width / 2; y: stand.height - height / 2 }
                        }
                        Timer { interval: 6000; repeat: true; running: home.visible && !still.hovered && win.active && stand.apps.length > 1; onTriggered: swap.restart() }
                        SequentialAnimation {
                            id: swap
                            NumberAnimation { target: words; property: "opacity"; to: 0; duration: 220 }
                            ScriptAction { script: stand.at++ }
                            NumberAnimation { target: words; property: "opacity"; to: 1; duration: 320 }
                        }
                        Item {
                            id: words
                            anchors.fill: parent
                            ColumnLayout {
                                anchors { left: parent.left; leftMargin: 32; right: mark.left; rightMargin: 24; verticalCenter: parent.verticalCenter }
                                spacing: 6
                                Label { text: "오늘의 추천"; color: Qt.hsla(Math.max(0, win.point.hslHue), win.point.hslSaturation, 0.72, 1); font { pixelSize: 13; bold: true } }
                                Label { text: stand.app ? stand.app.name : ""; color: "#fff"; font { pixelSize: 28; bold: true } Layout.fillWidth: true; elide: Text.ElideRight }
                                Label { text: stand.app ? stand.app.summary : ""; color: "#D6D0CC"; font.pixelSize: 15; Layout.fillWidth: true; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight }
                                Push { Layout.topMargin: 8; text: "자세히 보기"; strong: true; onClicked: win.look(stand.app.id) }
                            }
                            Icon { id: mark; width: 112; height: 112; anchors { right: parent.right; rightMargin: 52; verticalCenter: parent.verticalCenter } from: stand.app ? stand.app.icon : ""; word: stand.app ? stand.app.name : "" }
                        }
                        Rectangle { anchors { fill: parent; margins: -14 } color: "transparent"; radius: 38; border { width: 14; color: win.ground } }      // 네모난 모서리를 가려 둥글게
                        HoverHandler { id: still }
                    }

                    Repeater {
                        model: market.kinds
                        Column {
                            id: rack
                            required property string modelData
                            readonly property var apps: { win.turn; return market.picked(modelData); }
                            width: shelf.width
                            spacing: 12
                            visible: apps.length > 0
                            RowLayout {
                                width: parent.width
                                Label { text: rack.modelData; font { pixelSize: 18; bold: true } Layout.fillWidth: true }
                                Label { text: "모두 보기"; color: win.tone; font { pixelSize: 13; bold: true; underline: all.hovered } HoverHandler { id: all; cursorShape: Qt.PointingHandCursor } TapHandler { onTapped: win.go("kind", rack.modelData) } }
                            }
                            Grid {
                                columns: main.columns
                                spacing: 12
                                Repeater {
                                    model: rack.apps.slice(0, main.columns * 2)
                                    Card { required property var modelData; app: modelData; width: (rack.width - 12 * (main.columns - 1)) / main.columns }
                                }
                            }
                        }
                    }
                }
            }

            // 분류, 검색 결과, 내 앱
            GridView {
                id: grid
                readonly property bool mine: win.page === "mine"
                anchors { fill: parent; leftMargin: main.pad; rightMargin: main.pad - 12 }
                visible: ["kind", "search", "mine"].includes(win.page) && !(market.loading && !mine) && !(market.trouble !== "" && !mine)
                clip: true
                cellWidth: Math.floor(width / (mine ? Math.min(2, main.columns) : main.columns)); cellHeight: 104
                cacheBuffer: 400
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                readonly property var found: {
                    win.turn;
                    if (win.page === "kind") return market.of_kind(win.section);
                    if (win.page === "search") return market.search(win.asked);
                    if (mine) { win.beat; return market.mine(); }
                    return [];
                }
                // 내용이 같으면 그대로 두어서, 진행률이 바뀔 때마다 목록이 깜빡이지 않게 함
                property string seen: ""
                onFoundChanged: { const key = win.page + JSON.stringify(found); if (key !== seen) { const stay = mine ? contentY : 0; seen = key; model = found; if (mine) contentY = stay; } }
                delegate: Item {
                    required property var modelData
                    width: grid.cellWidth; height: grid.cellHeight
                    Card { width: parent.width - 12; app: modelData; manage: grid.mine }
                }
                header: Item {
                    width: grid.width - 12
                    height: 52
                    Label {
                        anchors { left: parent.left; verticalCenter: parent.verticalCenter; verticalCenterOffset: -6 }
                        font { pixelSize: 22; bold: true }
                        text: win.page === "mine" ? "내 앱" : win.page === "search" ? "'" + win.asked + "' 검색 결과" : win.section
                    }
                    Row {
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter; verticalCenterOffset: -6 }
                        visible: grid.mine && grid.count > 0
                        Push {
                            readonly property var now: { win.beat; return market.state("update"); }
                            text: now.now === "work" || now.now === "wait" ? "업데이트 중 " + Math.round(now.progress * 100) + "%" : market.updates ? "모두 업데이트 (" + market.updates + ")" : "업데이트 확인"
                            strong: market.updates > 0
                            onClicked: market.update_all()
                        }
                    }
                }
                footer: Item {
                    // 찾는 앱이 없을 때를 위한 우분투 저장소
                    readonly property bool offer: win.page === "search" && !market.ubuntu
                    width: grid.width - 12
                    height: offer ? 110 : 24
                    Row {
                        visible: parent.offer
                        anchors.centerIn: parent
                        spacing: 14
                        Label { text: "찾는 앱이 없나요?"; color: win.soft; anchors.verticalCenter: parent.verticalCenter }
                        Push {
                            readonly property var now: { win.beat; return market.state("ubuntu-list"); }
                            text: now.now === "work" || now.now === "wait" ? "목록을 받는 중…" : "우분투 저장소에서도 찾기"
                            onClicked: market.add_ubuntu()
                        }
                    }
                }
                Notice {
                    anchors.centerIn: parent
                    visible: grid.count === 0
                    head: grid.mine ? "아직 설치한 앱이 없습니다" : "찾은 앱이 없습니다"
                    body: grid.mine ? "추천에서 마음에 드는 앱을 받아 보세요." : "다른 말로 찾아 보세요. 카카오톡처럼 윈도우나 휴대폰용으로만 나온 앱은 여기에 없습니다."
                }
            }

            // 앱 하나
            Flickable {
                id: detail
                anchors.fill: parent
                visible: win.page === "detail"
                contentHeight: info.height + 40
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                readonly property var app: { win.turn; return market.detail(win.shown); }
                readonly property var now: { win.beat; return market.state(win.shown); }
                onAppChanged: contentY = 0
                Column {
                    id: info
                    x: main.pad; width: parent.width - main.pad * 2
                    spacing: 22
                    Push { text: "← 뒤로"; onClicked: win.leave() }
                    RowLayout {
                        width: parent.width
                        spacing: 20
                        Icon { Layout.preferredWidth: 96; Layout.preferredHeight: 96; from: detail.app.icon ?? ""; word: detail.app.name ?? "" }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 5
                            Label { text: detail.app.name ?? ""; font { pixelSize: 26; bold: true } Layout.fillWidth: true; elide: Text.ElideRight }
                            Label { text: detail.app.summary ?? ""; color: win.soft; font.pixelSize: 15; Layout.fillWidth: true; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight }
                            Row {
                                spacing: 6
                                visible: detail.app.verified ?? false
                                Badge { anchors.verticalCenter: parent.verticalCenter }
                                Label { text: "만든 곳이 직접 올린 앱"; color: win.tone; font { pixelSize: 13; bold: true } }
                            }
                        }
                        ColumnLayout {
                            spacing: 8
                            Action { app: win.shown; big: true }
                            Push { Layout.fillWidth: true; visible: detail.now.mine && detail.now.now === "open"; text: "삭제"; onClicked: sure.ask("remove", win.shown, "'" + detail.app.name + "' 앱을 지울까요? 앱에서 만든 자료는 남습니다.", "삭제") }
                        }
                    }
                    ListView {
                        width: parent.width; height: 280
                        visible: count > 0
                        orientation: ListView.Horizontal
                        spacing: 12
                        clip: true
                        model: detail.app.shots ?? []
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.horizontal: ScrollBar {}
                        delegate: Rectangle {
                            required property string modelData
                            height: 264; radius: 14; clip: true
                            width: shot.status === Image.Ready ? shot.implicitWidth * 264 / shot.implicitHeight : 420
                            color: win.hover
                            Image { id: shot; anchors.fill: parent; source: modelData; asynchronous: true; fillMode: Image.PreserveAspectFit; mipmap: true }
                        }
                    }
                    Text {
                        width: Math.min(parent.width, 760)
                        visible: text !== ""
                        text: detail.app.about ?? ""
                        textFormat: Text.StyledText
                        wrapMode: Text.Wrap
                        color: win.ink
                        lineHeight: 1.35
                        font.pixelSize: 14
                    }
                    Rectangle {
                        width: parent.width; height: facts.height + 32; radius: 16
                        color: win.sheet; border { width: 1; color: win.line }
                        GridLayout {
                            id: facts
                            x: 20; y: 16; width: parent.width - 40
                            columns: 2; columnSpacing: 24; rowSpacing: 9
                            Label { text: "만든 곳"; color: win.soft } Label { text: detail.app.maker || "적혀 있지 않음"; Layout.fillWidth: true; elide: Text.ElideRight }
                            Label { text: "라이선스"; color: win.soft } Label { text: detail.app.license ?? ""; Layout.fillWidth: true; wrapMode: Text.Wrap }
                            Label { text: "받는 곳"; color: win.soft } Label { text: detail.app.source === "ubuntu" ? "우분투 저장소 (배포판이 묶은 앱)" : detail.app.verified ? "Flathub" : "Flathub (만든 곳이 아닌 사람이 올렸을 수 있음)"; Layout.fillWidth: true; wrapMode: Text.Wrap }
                            Label { text: "누리집"; color: win.soft; visible: link.visible }
                            Label { id: link; visible: (detail.app.site ?? "") !== ""; text: detail.app.site ?? ""; color: win.tone; font.underline: over.hovered; Layout.fillWidth: true; elide: Text.ElideRight; HoverHandler { id: over; cursorShape: Qt.PointingHandCursor } TapHandler { onTapped: market.visit(detail.app.site) } }
                        }
                    }
                    Label { width: parent.width; wrapMode: Text.Wrap; color: win.soft; font.pixelSize: 12; text: "앱의 이름과 그림은 각 만든 곳의 것입니다. SonogonOS는 앱을 보관하거나 보증하지 않으며, 받는 곳에서 바로 설치합니다." }
                }
            }
        }
    }

    // ------------------------------------------------ 확인 창과 알림

    Rectangle {
        id: sure
        property string what: ""
        property string app: ""
        property bool agreed: false
        property bool open: false
        function ask(kind, id, text, yes) { what = kind; app = id; question.text = text; ok.text = yes; open = true; ok.forceActiveFocus(); }
        anchors.fill: parent
        color: "#99000000"
        visible: opacity > 0
        opacity: open ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 160 } }
        MouseArea { anchors.fill: parent; hoverEnabled: true; onClicked: sure.open = false; onWheel: wheel => wheel.accepted = true }
        Keys.onEscapePressed: open = false
        Rectangle {
            anchors.centerIn: parent
            width: 380; height: inner.height + 48; radius: 20
            color: win.sheet
            scale: sure.open ? 1 : 0.9
            Behavior on scale { NumberAnimation { duration: 260; easing.type: Easing.OutBack } }
            MouseArea { anchors.fill: parent }
            Column {
                id: inner
                x: 24; y: 24; width: parent.width - 48
                spacing: 20
                Label { id: question; width: parent.width; wrapMode: Text.Wrap; lineHeight: 1.3; font.pixelSize: 15 }
                Row {
                    anchors.right: parent.right
                    spacing: 8
                    Push { text: "취소"; onClicked: sure.open = false }
                    Push {
                        id: ok
                        strong: true
                        onClicked: {
                            sure.open = false;
                            if (sure.what === "quit") { sure.agreed = true; win.close(); }
                            else market.remove(sure.app);
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: toast
        property alias text: words2.text
        property bool showing: false
        z: 5
        anchors { horizontalCenter: main.horizontalCenter; bottom: parent.bottom; bottomMargin: showing ? 24 : -60 }
        width: Math.min(words2.implicitWidth + 40, main.width - 40); height: words2.height + 24; radius: 22
        color: win.dark ? "#F2F2F2" : "#1B1B1B"
        opacity: showing ? 1 : 0
        Behavior on anchors.bottomMargin { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }
        Behavior on opacity { NumberAnimation { duration: 200 } }
        Label { id: words2; anchors.centerIn: parent; width: Math.min(implicitWidth, main.width - 80); wrapMode: Text.Wrap; color: win.dark ? "#171717" : "#fff" }
        Timer { id: hush; interval: 4200; onTriggered: toast.showing = false }
    }
}
