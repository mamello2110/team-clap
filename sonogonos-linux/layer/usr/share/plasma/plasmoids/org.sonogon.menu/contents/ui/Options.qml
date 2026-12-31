// 앱을 오른쪽 버튼으로 눌렀을 때의 메뉴: 즐겨찾기와, kicker가 알려 주는 일(바탕화면에 추가, 작업 표시줄에 고정 등)
import QtQuick
import org.kde.plasma.extras as PlasmaExtras

Item {
    id: options
    property var home
    property var last: null

    Component { id: whole; PlasmaExtras.Menu { placement: PlasmaExtras.Menu.BottomPosedLeftAlignedPopup } }
    Component { id: one; PlasmaExtras.MenuItem { } }

    function show(item, model, row, data, x, y) {
        if (last) last.destroy();
        const m = last = whole.createObject(item, { visualParent: item });
        function add(text, icon, work) {
            const i = one.createObject(m, { text: text, icon: icon ?? "" });
            if (work) i.clicked.connect(work); else i.section = true;
            m.addMenuItem(i);
        }
        function line() { m.addMenuItem(one.createObject(m, { separator: true })); }

        const favorites = home.owner.rootModel.favoritesModel, id = data.favoriteId;
        let any = false;
        if (id && favorites.enabled) {
            const has = favorites.isFavorite(id);
            add(has ? "즐겨찾기에서 빼기" : "즐겨찾기에 넣기", has ? "bookmark-remove" : "bookmark-new", () => has ? favorites.removeFavorite(id) : favorites.addFavorite(id));
            any = true;
        }
        const more = data.hasActionList ? data.actionList : [];
        if (any && more && more.length) line();
        for (const a of more ?? []) {
            if (a.type === "separator") line();
            else if (a.type === "title") add(a.text, a.icon);
            else if (a.subActions) for (const b of a.subActions) add(b.text, b.icon, () => home.start(model, row, b.actionId, b.actionArgument));
            else add(a.text, a.icon, () => home.start(model, row, a.actionId, a.actionArgument));
            any = true;
        }
        if (/^wine-/.test(home.owner.bare(id))) {    // 와인이 만든 바로 가기
            if (any) line();
            add("프로그램 지우기…", "edit-delete", () => { home.close(); home.owner.removeWindowsApps(); });
            any = true;
        }
        if (any) m.open(x, y);
    }
}
