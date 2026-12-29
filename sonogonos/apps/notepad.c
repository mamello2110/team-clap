// 메모장
#include "../kernel/fs.h"
#include "../kernel/wm.h"

enum { TEXT_MAX = 30000, BAR = 46, PAD = 16, ROW = 23, UNDO_MAX = 24 };
enum { EDIT, NAMING, CONFIRM, OVERWRITE };           // 위쪽 막대가 묻고 있는 것

struct snapshot { u16 *text; int len, cur; };
struct note {
    u16 text[TEXT_MAX];
    int len, cur, anchor;                            // anchor != cur 이면 그 사이가 선택됨
    int line[TEXT_MAX + 1], lines;                   // 각 줄의 시작 위치
    int top;                                         // 맨 위에 보이는 줄
    int want_x;                                      // 위아래로 움직일 때 지킬 가로 위치 (-1 = 새로)
    int mode;
    bool modified, composing, selecting, close_after, caret;
    u32 caret_ms, edit_ms;
    struct field name;
    struct snapshot undo[UNDO_MAX];
    int undos;
};

static u16 *clip;
static int clip_len;

static int char_w(u16 c) { return c == '\t' ? 32 : gfx_char_w(c, FONT_UI); }
static int rows(const struct window *w) { return imax(1, (w->h - BAR - 14) / ROW); }

static void layout(struct window *w)
{
    struct note *n = w->state;
    int width = w->w - 2 * PAD - 8, x = 0, word = 0;
    n->line[0] = 0;
    n->lines = 1;
    for (int i = 0; i < n->len && n->lines < COUNT(n->line); i++) {
        u16 c = n->text[i];
        if (c == '\n') { n->line[n->lines++] = word = i + 1; x = 0; continue; }
        int cw = char_w(c);
        if (x + cw > width && c != ' ') {
            int start = n->line[n->lines - 1];
            int from = word > start && c < 128 && n->text[i - 1] < 128 ? word : i;   // 영어는 단어째로
            if (from == start) from = i;
            n->line[n->lines++] = from;
            x = 0;
            for (int k = from; k < i; k++) x += char_w(n->text[k]);
        }
        x += cw;
        if (c == ' ' || c >= 128) word = i + 1;
    }
}

static int line_of(const struct note *n, int at)
{
    int lo = 0, hi = n->lines - 1;
    while (lo < hi) {
        int m = (lo + hi + 1) / 2;
        if (n->line[m] <= at) lo = m;
        else hi = m - 1;
    }
    return lo;
}

static int line_end(const struct note *n, int l)     // 줄바꿈 문자를 뺀 끝
{
    if (l == n->lines - 1) return n->len;
    int e = n->line[l + 1];
    return e > n->line[l] && n->text[e - 1] == '\n' ? e - 1 : e;
}

static int x_of(const struct note *n, int l, int at)
{
    int x = 0;
    for (int i = n->line[l]; i < at; i++) x += char_w(n->text[i]);
    return x;
}

static int at_x(const struct note *n, int l, int x)
{
    int i = n->line[l], e = line_end(n, l);
    if (l < n->lines - 1 && e == n->line[l + 1]) e--;           // 자동 줄바꿈된 줄의 끝은 다음 줄에 속함
    for (; i < e; i++) {
        int cw = char_w(n->text[i]);
        if (x < cw / 2) break;
        x -= cw;
    }
    return i;
}

static void show_caret(struct note *n) { n->caret = true; n->caret_ms = ticks_ms; }

static void reveal(struct window *w)
{
    struct note *n = w->state;
    int l = line_of(n, n->cur), h = rows(w);
    if (l < n->top) n->top = l;
    if (l >= n->top + h) n->top = l - h + 1;
    n->top = iclamp(n->top, 0, imax(0, n->lines - h));
}

static void retitle(struct window *w)
{
    struct note *n = w->state;
    char t[96];
    fmt(t, sizeof t, "%s%s - 메모장", n->modified ? "*" : "", *w->doc ? w->doc : "제목 없음");
    wm_title(w, t);
}

static void changed(struct window *w)
{
    struct note *n = w->state;
    n->modified = true;
    n->want_x = -1;
    layout(w);
    reveal(w);
    show_caret(n);
    retitle(w);
    wm_redraw(w);
}

static void remember(struct note *n, bool typing)    // 되돌리기용. 이어서 친 글자는 한 묶음
{
    bool same = typing && ticks_ms - n->edit_ms < 700 && n->undos;
    n->edit_ms = typing ? ticks_ms : 0;
    if (same) return;
    u16 *copy = kmalloc(n->len * 2);
    if (!copy) return;
    memcpy(copy, n->text, n->len * 2);
    if (n->undos == UNDO_MAX) {
        kfree(n->undo[0].text);
        memmove(&n->undo[0], &n->undo[1], (UNDO_MAX - 1) * sizeof n->undo[0]);
        n->undos--;
    }
    n->undo[n->undos++] = (struct snapshot){ copy, n->len, n->cur };
}

static void cut(struct note *n, int from, int to)
{
    memmove(n->text + from, n->text + to, (n->len - to) * 2);
    n->len -= to - from;
    n->cur = n->anchor = from;
}

static bool cut_selection(struct note *n)
{
    if (n->cur == n->anchor) return false;
    cut(n, imin(n->cur, n->anchor), imax(n->cur, n->anchor));
    return true;
}

static void insert(struct note *n, const u16 *s, int count)
{
    cut_selection(n);
    count = imin(count, TEXT_MAX - n->len);
    memmove(n->text + n->cur + count, n->text + n->cur, (n->len - n->cur) * 2);
    memcpy(n->text + n->cur, s, count * 2);
    n->len += count;
    n->cur = n->anchor = n->cur + count;
}

static void uncompose(struct note *n)                // 조합 중이던 글자를 본문에서 잠시 뺌
{
    if (n->composing) cut(n, n->cur - 1, n->cur);
    n->composing = false;
}

static void copy_selection(struct note *n)
{
    int a = imin(n->cur, n->anchor), b = imax(n->cur, n->anchor);
    u16 *c = a == b ? NULL : kmalloc((b - a) * 2);
    if (!c) return;
    kfree(clip);
    memcpy(c, n->text + a, (b - a) * 2);
    clip = c;
    clip_len = b - a;
}

static bool write_file(struct window *w, const char *name)
{
    struct note *n = w->state;
    char *buf = kmalloc(n->len * 3 + 4);
    if (!buf) return false;
    bool ok = fs_write(name, buf, utf8_from_u16(buf, n->len * 3 + 4, n->text, n->len));
    kfree(buf);
    if (!ok) return false;
    strcopy(w->doc, name, sizeof w->doc);
    n->modified = false;
    n->mode = EDIT;
    retitle(w);
    wm_redraw(w);
    if (n->close_after) wm_close(w);
    return true;
}

static void set_mode(struct window *w, int mode)
{
    struct note *n = w->state;
    n->mode = mode;
    if (mode == EDIT) n->close_after = false;
    w->hot = w->down = -1;
    wm_redraw(w);
}

static void save(struct window *w)
{
    struct note *n = w->state;
    if (*w->doc) { write_file(w, w->doc); return; }
    ui_field_set(&n->name, "새 메모.txt");
    set_mode(w, NAMING);
}

static void name_done(struct window *w, bool overwrite)
{
    struct note *n = w->state;
    char name[NAME_MAX];
    ui_field_get(&n->name, name, sizeof name - 4);
    if (!*name) return;
    if (!str_ends(name, ".txt")) fmt(name + strlen(name), 5, ".txt");
    if (!overwrite && strcmp(name, w->doc) && fs_find(name)) set_mode(w, OVERWRITE);
    else write_file(w, name);
}

static int bar(struct window *w, struct button *b)   // 위쪽 막대의 단추들
{
    struct note *n = w->state;
    int x = w->w - 10;
    switch (n->mode) {
    case EDIT:
        b[0] = (struct button){ { 10, 8, 92, 30 }, "새로 만들기", BTN_FLAT };
        b[1] = (struct button){ { 104, 8, 50, 30 }, "열기", BTN_FLAT };
        b[2] = (struct button){ { 156, 8, 50, 30 }, "저장", BTN_FLAT };
        b[3] = (struct button){ { 208, 8, 124, 30 }, "다른 이름으로 저장", BTN_FLAT };
        return 4;
    case CONFIRM:
        b[2] = (struct button){ { x - 56, 8, 56, 30 }, "취소", BTN_NORMAL };
        b[1] = (struct button){ { x - 152, 8, 90, 30 }, "저장 안 함", BTN_NORMAL };
        b[0] = (struct button){ { x - 214, 8, 56, 30 }, "저장", BTN_ACCENT };
        return 3;
    }
    b[1] = (struct button){ { x - 56, 8, 56, 30 }, "취소", BTN_NORMAL };
    b[0] = (struct button){ { x - 130, 8, 68, 30 }, n->mode == NAMING ? "저장" : "바꾸기", BTN_ACCENT };
    return 2;
}

static rect name_rect(struct window *w) { return (rect){ 82, 8, imax(60, w->w - 82 - 150), 30 }; }

static void press(struct window *w, int hit)
{
    struct note *n = w->state;
    extern const struct app app_notepad;
    if (n->mode == EDIT) {
        if (hit == 0) wm_open(&app_notepad, "");
        if (hit == 1) wm_open(app_list[0], "");
        if (hit == 2) save(w);
        if (hit == 3) ui_field_set(&n->name, *w->doc ? w->doc : "새 메모.txt"), set_mode(w, NAMING);
    } else if (n->mode == NAMING) {
        if (hit == 0) name_done(w, false);
        else set_mode(w, EDIT);
    } else if (n->mode == OVERWRITE) {
        if (hit == 0) name_done(w, true);
        else set_mode(w, NAMING);
    } else {
        if (hit == 0) n->close_after = true, save(w);
        if (hit == 1) wm_close(w);
        if (hit == 2) set_mode(w, EDIT);
    }
}

static rect scroll_thumb(struct window *w)
{
    struct note *n = w->state;
    int h = rows(w), area = w->h - BAR - 8;
    if (n->lines <= h) return (rect){ 0, 0, 0, 0 };
    int size = imax(28, area * h / n->lines);
    return (rect){ w->w - 11, BAR + 4 + (area - size) * n->top / (n->lines - h), 6, size };
}

static void draw(struct window *w)
{
    struct note *n = w->state;
    struct button b[4];
    int nb = bar(w, b);
    gfx_fill(0, 0, w->w, w->h, WHITE);
    gfx_fill(0, 0, w->w, BAR, n->mode == EDIT ? WHITE : gfx_mix(WHITE, theme.accent, 24));
    gfx_fill(0, BAR - 1, w->w, 1, LINE);
    if (n->mode == NAMING) {
        gfx_text(16, 13, "파일 이름", FONT_UI, INK);
        ui_field(w, &n->name, name_rect(w), true);
    } else if (n->mode != EDIT) {
        gfx_text_fit(16, 13, b[0].r.x - 26, n->mode == CONFIRM ? "변경 내용을 저장할까요?" : "같은 이름의 파일이 있습니다. 바꿀까요?", FONT_UI, INK);
    } else if (w->w > 430) {
        char s[24];
        fmt(s, sizeof s, "%d자", n->len);
        gfx_text(w->w - 16 - gfx_text_w(s, FONT_UI), 13, s, FONT_UI, SUB);
    }
    ui_buttons(w, b, nb);

    int a = imin(n->cur, n->anchor), z = imax(n->cur, n->anchor), cl = line_of(n, n->cur);
    rect old = gfx_push_clip(0, BAR, w->w, w->h - BAR);
    for (int l = n->top; l < n->lines && l <= n->top + rows(w); l++) {
        int x = PAD, y = BAR + 8 + (l - n->top) * ROW, e = line_end(n, l);
        for (int i = n->line[l]; i < e; i++) {
            int cw = char_w(n->text[i]);
            if (i >= a && i < z) gfx_fill(x, y, cw, ROW, gfx_mix(WHITE, theme.accent, 80));
            if (n->text[i] > ' ') gfx_char(x, y + 1, n->text[i], FONT_UI, INK);
            if (n->composing && i == n->cur - 1) gfx_fill(x, y + ROW - 2, cw, 1, INK);
            x += cw;
        }
        if (e >= a && e < z) gfx_fill(x, y, 5, ROW, gfx_mix(WHITE, theme.accent, 80));
        if (l == cl && n->caret && n->mode == EDIT && wm_focused(w))
            gfx_fill(PAD + x_of(n, l, n->cur), y + 1, 2, ROW - 3, theme.accent);
    }
    gfx_pop_clip(old);
    rect t = scroll_thumb(w);
    if (t.w) gfx_round(t.x, t.y, t.w, t.h, 3, 0xBDBDB6, 256);
}

static void move_to(struct window *w, int at, bool extend)
{
    struct note *n = w->state;
    n->cur = iclamp(at, 0, n->len);
    if (!extend) n->anchor = n->cur;
    n->edit_ms = 0;
    show_caret(n);
    reveal(w);
    wm_redraw(w);
}

static void move_lines(struct window *w, int by, bool extend)
{
    struct note *n = w->state;
    int l = line_of(n, n->cur), want = n->want_x >= 0 ? n->want_x : x_of(n, l, n->cur);
    int to = l + by;
    move_to(w, to < 0 ? 0 : to >= n->lines ? n->len : at_x(n, to, want), extend);
    n->want_x = want;
}

static int at_point(struct window *w, int x, int y)
{
    struct note *n = w->state;
    int l = iclamp(n->top + (y - BAR - 8 + ROW) / ROW - 1, 0, n->lines - 1);
    return at_x(n, l, x - PAD);
}

static void edit_key(struct window *w, const struct event *e)
{
    struct note *n = w->state;
    bool shift = e->mods & MOD_SHIFT;
    if (e->mods & MOD_CTRL) switch (e->base) {
        case 'a': n->anchor = 0; n->cur = n->len; wm_redraw(w); return;
        case 'c': copy_selection(n); return;
        case 'x':
            copy_selection(n);
            if (n->cur != n->anchor) remember(n, false), cut_selection(n), changed(w);
            return;
        case 'v': if (clip_len) remember(n, false), insert(n, clip, clip_len), changed(w); return;
        case 's': save(w); return;
        case 'z':
            if (!n->undos) return;
            struct snapshot s = n->undo[--n->undos];
            memcpy(n->text, s.text, s.len * 2);
            n->len = s.len;
            n->cur = n->anchor = s.cur;
            n->edit_ms = 0;
            kfree(s.text);
            changed(w);
            return;
    }
    if (e->key != K_UP && e->key != K_DOWN && e->key != K_PGUP && e->key != K_PGDN) n->want_x = -1;
    int l = line_of(n, n->cur);
    switch (e->key) {
    case K_LEFT: move_to(w, !shift && n->cur != n->anchor ? imin(n->cur, n->anchor) : n->cur - 1, shift); break;
    case K_RIGHT: move_to(w, !shift && n->cur != n->anchor ? imax(n->cur, n->anchor) : n->cur + 1, shift); break;
    case K_UP: move_lines(w, -1, shift); break;
    case K_DOWN: move_lines(w, 1, shift); break;
    case K_PGUP: move_lines(w, -rows(w), shift); break;
    case K_PGDN: move_lines(w, rows(w), shift); break;
    case K_HOME: move_to(w, e->mods & MOD_CTRL ? 0 : n->line[l], shift); break;
    case K_END: move_to(w, e->mods & MOD_CTRL ? n->len : line_end(n, l), shift); break;
    case K_ENTER: remember(n, false); insert(n, (u16[]){ '\n' }, 1); changed(w); break;
    case K_TAB: remember(n, true); insert(n, (u16[]){ ' ', ' ', ' ', ' ' }, 4); changed(w); break;
    case K_BACK: case K_DEL: {
        int to = e->key == K_BACK ? n->cur - 1 : n->cur + 1;
        if (n->cur == n->anchor && (to < 0 || to > n->len)) break;
        remember(n, true);
        if (!cut_selection(n)) cut(n, imin(n->cur, to), imax(n->cur, to));
        changed(w);
        break;
    }
    }
}

static void event(struct window *w, const struct event *e)
{
    struct note *n = w->state;
    struct button b[4];
    int nb = bar(w, b), hit = ui_buttons_event(w, b, nb, e);
    if (hit >= 0) { press(w, hit); return; }

    if (e->type == EV_TICK) {
        if (n->mode == EDIT && wm_focused(w) && ticks_ms - n->caret_ms >= 530) {
            n->caret = !n->caret;
            n->caret_ms = ticks_ms;
            int l = line_of(n, n->cur);
            wm_redraw_part(w, PAD + x_of(n, l, n->cur) - 1, BAR + 8 + (l - n->top) * ROW, 4, ROW);
        }
        return;
    }
    if (e->type == EV_RESIZE) { layout(w); reveal(w); return; }
    if (e->type == EV_WHEEL) {
        n->top = iclamp(n->top + e->wheel * 3, 0, imax(0, n->lines - rows(w)));
        wm_redraw(w);
        return;
    }
    if (n->mode != EDIT) {
        if (e->type == EV_KEY && e->key == K_ESC) set_mode(w, n->mode == OVERWRITE ? NAMING : EDIT);
        else if (e->type == EV_KEY && e->key == K_ENTER) press(w, 0);
        else if (n->mode == NAMING && ui_field_event(&n->name, e)) wm_redraw_part(w, 0, 0, w->w, BAR);
        return;
    }
    switch (e->type) {
    case EV_CHAR:
        if (!n->composing) remember(n, true);
        uncompose(n);
        insert(n, (u16[]){ e->ch }, 1);
        changed(w);
        break;
    case EV_PREEDIT: {
        u16 c = ime_preedit();
        if (!c && !n->composing) break;
        if (!n->composing) remember(n, true);
        uncompose(n);
        if (c && n->len < TEXT_MAX) insert(n, &c, 1), n->composing = true;
        changed(w);
        break;
    }
    case EV_KEY: edit_key(w, e); break;
    case EV_DOWN:
        if (e->button != BTN_LEFT || e->y < BAR) break;
        n->want_x = -1;
        if (e->clicks == 2) {                        // 두 번 누르면 낱말 선택
            int a = at_point(w, e->x, e->y), z = a;
            while (a > 0 && n->text[a - 1] > ' ') a--;
            while (z < n->len && n->text[z] > ' ') z++;
            n->anchor = a;
            move_to(w, z, true);
            break;
        }
        n->selecting = true;
        move_to(w, at_point(w, e->x, e->y), e->mods & MOD_SHIFT);
        break;
    case EV_MOVE: {
        int shape = e->y >= BAR ? CURSOR_TEXT : CURSOR_ARROW;
        w->cursor = shape;
        if (!n->selecting) break;
        int at = at_point(w, e->x, e->y);
        if (at != n->cur) move_to(w, at, true);
        break;
    }
    case EV_UP: n->selecting = false; break;
    }
}

static bool open(struct window *w, const char *arg)
{
    struct note *n = w->state;
    struct file *f = fs_find(arg);
    if (f) {
        n->len = utf8_to_u16(n->text, TEXT_MAX, (const char *)f->data, f->size);
        strcopy(w->doc, arg, sizeof w->doc);
    }
    n->want_x = -1;
    layout(w);
    show_caret(n);
    retitle(w);
    return true;
}

static bool can_close(struct window *w)
{
    struct note *n = w->state;
    if (!n->modified || (!n->len && !*w->doc)) return true;
    set_mode(w, CONFIRM);
    return false;
}

static void closed(struct window *w)
{
    struct note *n = w->state;
    for (int i = 0; i < n->undos; i++) kfree(n->undo[i].text);
}

const struct app app_notepad = {
    .name = "메모장", .id = "notepad", .icon = ICON_NOTEPAD,
    .w = 560, .h = 420, .min_w = 350, .min_h = 180, .text_input = true, .state_size = sizeof(struct note),
    .open = open, .draw = draw, .event = event, .can_close = can_close, .closed = closed,
};
