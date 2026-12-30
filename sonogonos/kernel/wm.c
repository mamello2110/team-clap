#include "wm.h"
#include "fs.h"

enum { WIN_MAX = 16, DIRTY_MAX = 16, EDGE_R = 1, EDGE_B = 2 };
enum { PART_CLIENT, PART_TITLE, PART_CLOSE, PART_MAX, PART_MIN, PART_EDGE };
enum { POP_NONE, POP_START, POP_CALENDAR };
enum { TASK_START, TASK_APPS, TASK_IME = 50, TASK_CLOCK };           // TASK_APPS + n = n번째 앱
enum { START_RESTART = 100, START_POWER, CAL_PREV = 200, CAL_NEXT };
enum { BUTTON_W = 44, CELL = 96 };

struct theme theme = { 0xFF5B2E, false };

static struct window *z[WIN_MAX];                    // 뒤에서 앞 순서
static int nz;
static struct window *focus, *capture, *hover;       // 키보드 / 마우스 누른 채 / 마우스 아래
static rect dirty[DIRTY_MAX];
static int ndirty;

static struct window *dragged;                       // 옮기거나 크기를 바꾸는 창
static int drag_x, drag_y, drag_edges;               // edges가 0이면 이동
static struct window *title_hot;                     // 제목줄 단추
static int title_part = -1, title_down = -1;

static int task_hot = -1, popup, pop_hot = -1, desk_hot = -1, desk_sel = -1;
static int cal_year, cal_mon;
static struct datetime now;

static rect task_rect(int id);
static void set_popup(int p);

// ---------------------------------------------------------------- 다시 그릴 영역

static void damage(rect r)
{
    r = rect_and(r, (rect){ 0, 0, gfx_w, gfx_h });
    if (!r.w) return;
    for (int i = 0; i < ndirty; i++) {
        rect u = rect_or(r, dirty[i]);
        if (u.w * u.h > (r.w * r.h + dirty[i].w * dirty[i].h) * 5 / 4) continue;
        r = u;                                       // 가까우면 합치고 처음부터 다시 비교
        dirty[i] = dirty[--ndirty];
        i = -1;
    }
    if (ndirty == DIRTY_MAX) dirty[DIRTY_MAX - 1] = rect_or(dirty[DIRTY_MAX - 1], r);
    else dirty[ndirty++] = r;
}

static rect client(const struct window *w) { return (rect){ w->frame.x + 1, w->frame.y + TITLE_BAR, w->w, w->h }; }
static void damage_window(const struct window *w) { if (!w->minimized) damage(gfx_shadow_area(w->frame)); }
static void damage_title(const struct window *w)
{
    if (!w->minimized) damage((rect){ w->frame.x, w->frame.y, w->frame.w, TITLE_BAR });
}
static void damage_task(int id) { if (id >= 0) damage(task_rect(id)); }
static void damage_taskbar(void) { damage((rect){ 0, gfx_h - TASKBAR, gfx_w, TASKBAR }); }

void wm_redraw_part(struct window *w, int x, int y, int ww, int h)
{
    rect c = client(w);
    if (!w->minimized) damage(rect_and(c, (rect){ c.x + x, c.y + y, ww, h }));
}
void wm_redraw(struct window *w) { wm_redraw_part(w, 0, 0, w->w, w->h); }

void wm_title(struct window *w, const char *s)
{
    if (!strcmp(w->title, s)) return;
    strcopy(w->title, s, sizeof w->title);
    damage_title(w);
}

bool wm_focused(const struct window *w) { return w == focus; }

// ---------------------------------------------------------------- 창 열기, 닫기, 초점

static void send(struct window *w, struct event e) { if (!w->closing && w->app->event) w->app->event(w, &e); }

static void ime_commit(void)
{
    u32 c = ime_flush();
    if (c && focus) send(focus, (struct event){ .type = EV_CHAR, .ch = c });
}

static void set_focus(struct window *w)
{
    if (w) {
        if (w->minimized) w->minimized = false, damage_window(w);
        int i = 0;
        while (z[i] != w) i++;
        if (i != nz - 1) {
            memmove(&z[i], &z[i + 1], (nz - 1 - i) * sizeof *z);
            z[nz - 1] = w;
            damage_window(w);
        }
    }
    if (w == focus) return;
    ime_commit();
    struct window *old = focus;
    focus = w;
    if (old) send(old, (struct event){ .type = EV_BLUR }), damage_title(old), wm_redraw(old);
    if (w) send(w, (struct event){ .type = EV_FOCUS }), damage_title(w), wm_redraw(w);
    damage_taskbar();
}

static void focus_top(void)
{
    for (int i = nz - 1; i >= 0; i--)
        if (!z[i]->minimized && !z[i]->closing) { set_focus(z[i]); return; }
    set_focus(NULL);
}

static void set_frame(struct window *w, rect f)
{
    damage_window(w);
    bool sized = f.w != w->frame.w || f.h != w->frame.h;
    w->frame = f;
    w->home.w = 0;
    w->w = f.w - 2;
    w->h = f.h - TITLE_BAR - 1;
    damage_window(w);
    if (sized && w->state) send(w, (struct event){ .type = EV_RESIZE });
}

void wm_resize(struct window *w, int cw, int ch)
{
    rect f = w->frame;
    f.w = cw + 2;
    f.h = ch + TITLE_BAR + 1;
    f.x = iclamp(f.x, 0, imax(0, gfx_w - f.w));
    f.y = iclamp(f.y, 0, imax(0, gfx_h - TASKBAR - f.h));
    set_frame(w, f);
}

struct window *wm_open(const struct app *app, const char *arg)
{
    if (nz == WIN_MAX) return NULL;
    struct window *w = kmalloc(sizeof *w);
    void *state = kmalloc(app->state_size);
    if (!w || !state) { kfree(w); kfree(state); return NULL; }
    static int step;
    int room_h = gfx_h - TASKBAR;
    rect f = { 0, 0, imin(app->w + 2, gfx_w), imin(app->h + TITLE_BAR + 1, room_h) };
    f.x = iclamp((gfx_w - f.w) / 2 + (step % 5 - 2) * 34, 0, gfx_w - f.w);
    f.y = iclamp((room_h - f.h) / 2 + (step % 5 - 2) * 26, 0, room_h - f.h);
    step++;
    w->app = app;
    w->hot = w->down = -1;
    w->cursor = CURSOR_ARROW;
    strcopy(w->title, app->name, sizeof w->title);
    set_frame(w, f);
    w->state = state;
    if (!app->open(w, arg)) { kfree(state); kfree(w); return NULL; }
    z[nz++] = w;
    damage_window(w);
    set_focus(w);
    return w;
}

bool wm_open_file(const char *name)
{
    extern const struct app app_notepad, app_paint;
    if (!fs_find(name)) return false;
    const struct app *app = str_ends(name, ".pic") ? &app_paint : &app_notepad;
    for (int i = 0; i < nz; i++)
        if (z[i]->app == app && !strcmp(z[i]->doc, name)) { set_focus(z[i]); return true; }
    return wm_open(app, name) != NULL;
}

void wm_close(struct window *w) { w->closing = true; }

static bool ask_close(struct window *w)
{
    if (w->app->can_close && !w->app->can_close(w)) { set_focus(w); return false; }
    wm_close(w);
    return true;
}

// 앱이 자기 일을 끝낸 뒤에 치웁니다. (이벤트 처리 도중에 사라지지 않게)
static void reap(void)
{
    for (int i = 0; i < nz; i++) {
        struct window *w = z[i];
        if (!w->closing) continue;
        if (w->app->closed) w->app->closed(w);
        damage_window(w);
        damage_taskbar();
        memmove(&z[i], &z[i + 1], (--nz - i) * sizeof *z);
        if (capture == w) capture = NULL;
        if (hover == w) hover = NULL;
        if (dragged == w) dragged = NULL;
        if (title_hot == w) title_hot = NULL, title_part = title_down = -1;
        if (focus == w) ime_flush(), focus = NULL, focus_top();
        kfree(w->state);
        kfree(w);
        i = -1;
    }
}

static void minimize(struct window *w)
{
    damage_window(w);
    w->minimized = true;
    if (focus == w) focus_top();
    damage_taskbar();
}

static void snap(struct window *w, rect to, bool max)
{
    if (!w->snapped) w->before = w->frame;
    w->snapped = true;
    w->maximized = max;
    set_frame(w, to);
}

static void toggle_max(struct window *w)
{
    if (!w->app->min_w) return;
    if (w->maximized) {
        w->maximized = w->snapped = false;
        set_frame(w, w->before);
    } else snap(w, (rect){ 0, 0, gfx_w, gfx_h - TASKBAR }, true);
}

void wm_screen_changed(void)
{
    int h = gfx_h - TASKBAR;
    set_popup(POP_NONE);
    for (int i = 0; i < nz; i++) {
        struct window *w = z[i];
        rect home = w->home.w ? w->home : w->frame;
        rect f = { home.x, home.y, imin(home.w, gfx_w), imin(home.h, h) };
        f.x = iclamp(f.x, 0, gfx_w - f.w);
        f.y = iclamp(f.y, 0, h - f.h);
        set_frame(w, w->maximized ? (rect){ 0, 0, gfx_w, h } : f);
        if (!w->maximized && memcmp(&f, &home, sizeof f)) w->home = home;   // 다시 커지면 돌아가게
    }
    wm_theme_changed();
}

// ---------------------------------------------------------------- 바탕화면 아이콘: 0번 = 파일 앱, 나머지 = 저장된 파일

static int desk_count(void) { return 1 + fs_count; }

static rect desk_rect(int i)
{
    int rows = (gfx_h - TASKBAR - 16) / CELL;
    return (rect){ 10 + i / rows * CELL, 12 + i % rows * CELL, CELL - 4, CELL - 4 };
}

static int desk_at(int x, int y)
{
    for (int i = 0; i < desk_count(); i++)
        if (rect_has(desk_rect(i), x, y)) return i;
    return -1;
}

static void desk_open(int i)
{
    if (i == 0) wm_open(app_list[0], "");
    else if (i <= fs_count) wm_open_file(fs_files[i - 1]->name);
}

static void draw_label(int x, int y, int w, const char *s)     // 가운데 정렬, 최대 두 줄
{
    char line[NAME_MAX];
    const char *p = s;
    int used = 0;
    if (gfx_text_w(s, FONT_UI) > w) {
        while (*p) {
            const char *next = p;
            int cw = gfx_char_w(utf8_next(&next), FONT_UI);
            if (used + cw > w || (*p == '.' && strlen(p) <= 4)) break;   // 확장자는 통째로 다음 줄에
            used += cw;
            p = next;
        }
        memcpy(line, s, p - s);
        line[p - s] = 0;
        gfx_text(x + (w - used) / 2, y, line, FONT_UI, WHITE);
        s = p;
        y += 18;
    }
    int tw = imin(w, gfx_text_w(s, FONT_UI));
    gfx_text_fit(x + (w - tw) / 2, y, w, s, FONT_UI, WHITE);
}

static void draw_desktop(rect d)
{
    gfx_wallpaper(d);
    for (int i = 0; i < desk_count(); i++) {
        rect r = desk_rect(i);
        if (!rect_and(r, d).w) continue;
        if (i == desk_sel) gfx_round(r.x, r.y, r.w, r.h, 8, WHITE, 44);
        else if (i == desk_hot) gfx_round(r.x, r.y, r.w, r.h, 8, WHITE, 22);
        const char *name = i ? fs_files[i - 1]->name : app_list[0]->name;
        int icon = !i ? ICON_FILES : str_ends(name, ".pic") ? ICON_PICFILE : ICON_TEXTFILE;
        gfx_icon(r.x + (r.w - 44) / 2, r.y + 5, icon, 44);
        draw_label(r.x + 3, r.y + 51, r.w - 6, name);
    }
}

void wm_files_changed(void)
{
    desk_hot = desk_sel = -1;
    damage((rect){ 0, 0, gfx_w, gfx_h - TASKBAR });
}

void wm_theme_changed(void)
{
    gfx_wallpaper_make(theme.accent);
    damage((rect){ 0, 0, gfx_w, gfx_h });
}

// ---------------------------------------------------------------- 창 그리기

static void draw_title_button(const struct window *w, int part, int x)
{
    int y = w->frame.y, cx = (x + BUTTON_W / 2) * 16, cy = (y + TITLE_BAR / 2) * 16;
    bool hot = title_hot == w && title_part == part;
    u32 ink = w == focus ? 0x33332F : 0xA0A09A;
    if (hot) {
        bool down = title_down == part;
        gfx_fill(x, y, BUTTON_W, TITLE_BAR, part == PART_CLOSE ? (down ? 0xB52413 : 0xE5341D) : down ? 0xCFCFCA : 0xE0E0DB);
        ink = part == PART_CLOSE ? WHITE : INK;
    }
    if (part == PART_CLOSE) {
        gfx_stroke(cx - 72, cy - 72, cx + 72, cy + 72, 20, ink);
        gfx_stroke(cx + 72, cy - 72, cx - 72, cy + 72, 20, ink);
    } else if (part == PART_MIN) {
        gfx_fill(cx / 16 - 5, cy / 16, 10, 1, ink);
    } else if (w->maximized) {
        gfx_frame(cx / 16 - 3, cy / 16 - 5, 9, 9, ink);
        gfx_fill(cx / 16 - 5, cy / 16 - 3, 9, 9, hot ? 0xE0E0DB : PANEL);
        gfx_frame(cx / 16 - 5, cy / 16 - 3, 9, 9, ink);
    } else gfx_frame(cx / 16 - 5, cy / 16 - 5, 10, 10, ink);
}

static void draw_window(struct window *w, rect d)
{
    rect f = w->frame, c = client(w);
    u32 border = w == focus ? 0xB9B9B3 : 0xCFCFCA;
    if (!w->maximized) {
        gfx_shadow(f);
        gfx_corners_save(f);
    }
    gfx_fill(f.x, f.y, f.w, TITLE_BAR, PANEL);
    gfx_icon(f.x + 11, f.y + 10, w->app->icon, 16);
    int nbtn = w->app->min_w ? 3 : 2;
    gfx_text_fit(f.x + 35, f.y + 8, f.w - 45 - nbtn * BUTTON_W, w->title, FONT_BOLD, w == focus ? INK : 0x8A8A84);
    int x = f.x + f.w - 1;
    draw_title_button(w, PART_CLOSE, x -= BUTTON_W);
    if (w->app->min_w) draw_title_button(w, PART_MAX, x -= BUTTON_W);
    draw_title_button(w, PART_MIN, x -= BUTTON_W);

    gfx_view(rect_and(d, c), c.x, c.y);
    if (rect_and(d, c).w) w->app->draw(w);
    gfx_view(d, 0, 0);
    gfx_frame(f.x, f.y, f.w, f.h, border);
    if (!w->maximized) gfx_corners_round(f, border);
}

// ---------------------------------------------------------------- 작업표시줄

static rect task_rect(int id)
{
    int y = gfx_h - TASKBAR + 4, h = TASKBAR - 8;
    if (id == TASK_CLOCK) return (rect){ gfx_w - 118, y, 112, h };
    if (id == TASK_IME) return (rect){ gfx_w - 158, y, 36, h };
    int wide = (app_count + 1) * 48;
    int left = theme.taskbar_left ? 6 : imax(6, imin((gfx_w - wide) / 2, gfx_w - 166 - wide));   // 시계와 겹치지 않게
    return (rect){ left + id * 48 + 2, y, 44, h };
}

static int task_at(int x, int y)
{
    if (y < gfx_h - TASKBAR) return -1;
    y = iclamp(y, gfx_h - TASKBAR + 4, gfx_h - 5);   // 화면 맨 아래까지 눌리게
    if (rect_has(task_rect(TASK_CLOCK), x, y)) return TASK_CLOCK;
    if (rect_has(task_rect(TASK_IME), x, y)) return TASK_IME;
    for (int i = 0; i <= app_count; i++)
        if (rect_has(task_rect(i), x, y)) return i;
    return -1;
}

static rect tip_rect(int id)
{
    rect r = task_rect(id);
    int w = gfx_text_w(app_list[id - TASK_APPS]->name, FONT_UI) + 22;
    return (rect){ imax(4, r.x + (r.w - w) / 2), gfx_h - TASKBAR - 38, w, 30 };
}
static bool tip_shown(void) { return !popup && !dragged && task_hot >= TASK_APPS && task_hot < TASK_APPS + app_count; }
static void damage_tip(void) { if (tip_shown()) damage(tip_rect(task_hot)); }

static void draw_taskbar(void)
{
    gfx_fill(0, gfx_h - TASKBAR, gfx_w, TASKBAR, DARK);
    gfx_fill(0, gfx_h - TASKBAR, gfx_w, 1, 0x2E2E2C);
    for (int i = 0; i <= app_count; i++) {
        rect r = task_rect(i);
        bool active = i == TASK_START ? popup == POP_START : focus && focus->app == app_list[i - TASK_APPS];
        if (task_hot == i || active) gfx_round(r.x, r.y, r.w, r.h, 7, WHITE, active ? (task_hot == i ? 44 : 32) : 22);
        gfx_icon(r.x + 8, r.y + 5, i ? app_list[i - 1]->icon : ICON_LOGO, 28);
        bool running = false;
        for (int k = 0; i && k < nz; k++) running |= z[k]->app == app_list[i - 1];
        if (running) gfx_round(r.x + (active ? 14 : 19), r.y + r.h - 4, active ? 16 : 6, 3, 1, active ? theme.accent : DARK_SUB, 256);
    }

    rect r = task_rect(TASK_IME);
    if (task_hot == TASK_IME) gfx_round(r.x, r.y, r.w, r.h, 7, WHITE, 22);
    gfx_text_center(r.x, r.y, r.w, r.h, ime_hangul ? "한" : "A", FONT_BOLD, WHITE);

    static const char *const days[] = { "일", "월", "화", "수", "목", "금", "토" };
    char s[40];
    r = task_rect(TASK_CLOCK);
    if (task_hot == TASK_CLOCK || popup == POP_CALENDAR) gfx_round(r.x, r.y, r.w, r.h, 7, WHITE, 22);
    fmt(s, sizeof s, "%s %d:%02d", now.hour < 12 ? "오전" : "오후", (now.hour + 11) % 12 + 1, now.min);
    gfx_text(r.x + r.w - 8 - gfx_text_w(s, FONT_UI), r.y + 1, s, FONT_UI, WHITE);
    fmt(s, sizeof s, "%d.%d.%d %s", now.year, now.mon, now.day, days[now.wday]);
    gfx_text(r.x + r.w - 8 - gfx_text_w(s, FONT_UI), r.y + 19, s, FONT_UI, DARK_SUB);

    if (tip_shown()) {
        r = tip_rect(task_hot);
        gfx_round_frame(r.x, r.y, r.w, r.h, 6, DARK_LINE, 0x2A2A28);
        gfx_text_center(r.x, r.y, r.w, r.h, app_list[task_hot - TASK_APPS]->name, FONT_UI, WHITE);
    }
}

static void launch(const struct app *app)            // 작업표시줄에서 누름: 열기 / 앞으로 / 내리기
{
    struct window *found = NULL;
    for (int i = 0; i < nz; i++)
        if (z[i]->app == app && (!found || z[i] != focus)) { found = z[i]; if (z[i] != focus) break; }
    if (!found) wm_open(app, "");
    else if (found == focus) minimize(found);
    else set_focus(found);
}

// ---------------------------------------------------------------- 시작 메뉴와 달력

static rect popup_rect(void)
{
    if (popup == POP_CALENDAR) return (rect){ gfx_w - 294, gfx_h - TASKBAR - 326, 286, 318 };
    int w = 424, h = 342;
    return (rect){ theme.taskbar_left ? 8 : (gfx_w - w) / 2, gfx_h - TASKBAR - h - 8, w, h };
}

static rect popup_item(int id)
{
    rect p = popup_rect();
    switch (id) {
    case START_RESTART: return (rect){ p.x + p.w - 226, p.y + p.h - 46, 112, 36 };
    case START_POWER: return (rect){ p.x + p.w - 108, p.y + p.h - 46, 96, 36 };
    case CAL_PREV: return (rect){ p.x + p.w - 84, p.y + 12, 34, 32 };
    case CAL_NEXT: return (rect){ p.x + p.w - 46, p.y + 12, 34, 32 };
    }
    return (rect){ p.x + 12 + id % 4 * 100, p.y + 66 + id / 4 * 104, 100, 98 };
}

static int popup_at(int x, int y)
{
    static const int fixed[] = { START_RESTART, START_POWER, CAL_PREV, CAL_NEXT };
    if (!popup || !rect_has(popup_rect(), x, y)) return -1;
    for (int i = 0; i < 4; i++)
        if ((popup == POP_CALENDAR) == (fixed[i] >= CAL_PREV) && rect_has(popup_item(fixed[i]), x, y)) return fixed[i];
    for (int i = 0; popup == POP_START && i < app_count; i++)
        if (rect_has(popup_item(i), x, y)) return i;
    return -1;
}

static void set_popup(int kind)
{
    damage_tip();
    if (popup) damage(gfx_shadow_area(popup_rect()));
    popup = kind;
    pop_hot = -1;
    if (popup) damage(gfx_shadow_area(popup_rect()));
    if (popup == POP_CALENDAR) cal_year = now.year, cal_mon = now.mon;
    damage_taskbar();
}

static void hot_back(int id, rect r) { if (pop_hot == id) gfx_round(r.x, r.y, r.w, r.h, 8, WHITE, 26); }

static void draw_start(void)
{
    rect p = popup_rect();
    gfx_icon(p.x + 20, p.y + 18, ICON_LOGO, 28);
    gfx_text(p.x + 58, p.y + 22, "SonogonOS", FONT_BOLD, WHITE);
    for (int i = 0; i < app_count; i++) {
        rect r = popup_item(i);
        hot_back(i, r);
        gfx_icon(r.x + 28, r.y + 14, app_list[i]->icon, 44);
        gfx_text_center(r.x, r.y + 66, r.w, 20, app_list[i]->name, FONT_UI, WHITE);
    }
    gfx_fill(p.x + 1, p.y + p.h - 56, p.w - 2, 1, DARK_LINE);
    rect r = popup_item(START_RESTART);
    hot_back(START_RESTART, r);
    gfx_icon(r.x + 10, r.y + 8, ICON_SYM_RESTART, 20);
    gfx_text(r.x + 36, r.y + 8, "다시 시작", FONT_UI, WHITE);
    r = popup_item(START_POWER);
    hot_back(START_POWER, r);
    gfx_icon(r.x + 10, r.y + 8, ICON_SYM_POWER, 20);
    gfx_text(r.x + 36, r.y + 8, "끄기", FONT_UI, WHITE);
}

static void draw_calendar(void)
{
    static const char *const days[] = { "일", "월", "화", "수", "목", "금", "토" };
    rect p = popup_rect();
    char s[32];
    fmt(s, sizeof s, "%d년 %d월", cal_year, cal_mon);
    gfx_text(p.x + 20, p.y + 18, s, FONT_BOLD, WHITE);
    for (int i = CAL_PREV; i <= CAL_NEXT; i++) {
        rect r = popup_item(i);
        int cx = (r.x + r.w / 2) * 16, cy = (r.y + r.h / 2) * 16, d = i == CAL_PREV ? 40 : -40;
        hot_back(i, r);
        gfx_stroke(cx + d, cy - 72, cx - d, cy, 26, WHITE);
        gfx_stroke(cx - d, cy, cx + d, cy + 72, 26, WHITE);
    }
    int first = weekday(cal_year, cal_mon, 1), n = days_in_month(cal_year, cal_mon);
    for (int i = 0; i < 7; i++)
        gfx_text_center(p.x + 10 + i * 38, p.y + 54, 38, 24, days[i], FONT_UI, i ? DARK_SUB : 0xFF8A66);
    for (int d = 1; d <= n; d++) {
        int at = first + d - 1, x = p.x + 10 + at % 7 * 38, y = p.y + 82 + at / 7 * 37;
        bool today = d == now.day && cal_mon == now.mon && cal_year == now.year;
        if (today) gfx_round(x + 3, y + 1, 32, 32, 16, theme.accent, 256);
        fmt(s, sizeof s, "%d", d);
        gfx_text_center(x, y, 38, 34, s, today ? FONT_BOLD : FONT_UI, !today && at % 7 == 0 ? 0xFF8A66 : WHITE);
    }
}

static void draw_popup(void)
{
    rect p = popup_rect();
    gfx_shadow(p);
    gfx_round_frame(p.x, p.y, p.w, p.h, 11, DARK_LINE, 0x232321);
    if (popup == POP_START) draw_start();
    else draw_calendar();
}

// 저장하지 않은 창이 있으면 전원을 끄지 않고 그 창으로 데려갑니다.
static bool all_can_close(void)
{
    for (int i = nz - 1; i >= 0; i--)
        if (z[i]->app->can_close && !z[i]->app->can_close(z[i])) { set_focus(z[i]); return false; }
    return true;
}

static void popup_click(int id)
{
    if (id == CAL_PREV || id == CAL_NEXT) {
        cal_mon += id == CAL_NEXT ? 1 : -1;
        if (cal_mon == 0) cal_mon = 12, cal_year--;
        if (cal_mon == 13) cal_mon = 1, cal_year++;
        damage(popup_rect());
    } else if (id == START_RESTART || id == START_POWER) {
        set_popup(POP_NONE);
        if (!all_can_close()) return;
        if (id == START_POWER) sys_shutdown();
        sys_reboot();
    } else if (id >= 0) {
        set_popup(POP_NONE);
        wm_open(app_list[id], "");
    }
}

// ---------------------------------------------------------------- 알림: 위쪽 가운데에 잠깐 떴다가 사라짐

static char notice[160];
static u32 notice_ms;

static rect notice_rect(void)
{
    int w = imin(gfx_text_w(notice, FONT_UI) + 40, gfx_w - 16);
    return (rect){ (gfx_w - w) / 2, 14, w, 44 };
}

void wm_notice(const char *s)
{
    if (*notice) damage(gfx_shadow_area(notice_rect()));
    strcopy(notice, s, sizeof notice);
    notice_ms = ticks_ms;
    if (*notice) damage(gfx_shadow_area(notice_rect()));
}

static void draw_notice(void)
{
    rect r = notice_rect();
    gfx_shadow(r);
    gfx_round_frame(r.x, r.y, r.w, r.h, 8, DARK_LINE, 0x2A2A28);
    gfx_text_fit(r.x + 20, r.y + 12, r.w - 40, notice, FONT_UI, WHITE);
}

// ---------------------------------------------------------------- 합성

static void render(void)
{
    while (ndirty) {
        rect d = dirty[--ndirty];
        gfx_view(d, 0, 0);
        int from = -1;                               // 이 영역을 혼자 다 덮는 창부터 그리면 충분
        for (int i = nz - 1; i >= 0 && from < 0; i--) {
            rect f = z[i]->frame;
            if (!z[i]->maximized) f = (rect){ f.x, f.y + CORNER, f.w, f.h - 2 * CORNER };
            rect both = rect_and(f, d);
            if (!z[i]->minimized && both.w == d.w && both.h == d.h) from = i;
        }
        if (from < 0) draw_desktop(d);
        for (int i = imax(from, 0); i < nz; i++)
            if (!z[i]->minimized && rect_and(gfx_shadow_area(z[i]->frame), d).w) draw_window(z[i], d);
        if (d.y + d.h > gfx_h - TASKBAR - 40) draw_taskbar();
        if (popup && rect_and(gfx_shadow_area(popup_rect()), d).w) draw_popup();
        if (*notice) draw_notice();
        gfx_present(d.x, d.y, d.w, d.h);
    }
}

// ---------------------------------------------------------------- 마우스

static struct window *window_at(int x, int y, int *part, int *edges)
{
    for (int i = nz - 1; i >= 0; i--) {
        struct window *w = z[i];
        rect f = w->frame;
        if (w->minimized) continue;
        if (w->app->min_w && !w->maximized && rect_has((rect){ f.x, f.y, f.w + 5, f.h + 5 }, x, y)) {
            int e = (x >= f.x + f.w - 4 ? EDGE_R : 0) | (y >= f.y + f.h - 4 ? EDGE_B : 0);
            if (e && x >= f.x + f.w - 16) e |= y >= f.y + f.h - 16 ? EDGE_R | EDGE_B : 0;
            if (e == EDGE_R && y < f.y + TITLE_BAR) e = 0;
            if (e) { *part = PART_EDGE; *edges = e; return w; }
        }
        if (!rect_has(f, x, y)) continue;
        if (y >= f.y + TITLE_BAR) { *part = PART_CLIENT; return w; }
        int n = (f.x + f.w - 1 - x) / BUTTON_W;
        *part = n == 0 ? PART_CLOSE : n == 1 ? (w->app->min_w ? PART_MAX : PART_MIN)
              : n == 2 && w->app->min_w ? PART_MIN : PART_TITLE;
        return w;
    }
    return NULL;
}

static struct event at_client(const struct window *w, int type, const struct input *in)
{
    rect c = client(w);
    return (struct event){ .type = type, .x = in->x - c.x, .y = in->y - c.y,
                           .button = in->button, .wheel = in->wheel, .mods = in->mods };
}

static void set_hot(int *var, int v, void (*redraw)(int))
{
    if (*var == v) return;
    redraw(*var);
    *var = v;
    redraw(v);
}
static void redraw_pop(int id) { if (id >= 0 && popup) damage(popup_item(id)); }
static void redraw_desk(int id) { if (id >= 0 && id < desk_count()) damage(desk_rect(id)); }

static void set_title_hot(struct window *w, int part)
{
    if (part != PART_CLOSE && part != PART_MAX && part != PART_MIN) w = NULL, part = -1;
    if (w == title_hot && part == title_part) return;
    if (title_hot) damage_title(title_hot);
    title_hot = w;
    title_part = part;
    if (w) damage_title(w);
}

static void drag_to(int x, int y)
{
    struct window *w = dragged;
    rect f = w->frame;
    if (drag_edges) {
        if (drag_edges & EDGE_R) f.w = iclamp(x - drag_x, w->app->min_w + 2, gfx_w);
        if (drag_edges & EDGE_B) f.h = iclamp(y - drag_y, w->app->min_h + TITLE_BAR + 1, gfx_h - TASKBAR - f.y);
    } else {
        if (w->snapped) {                            // 붙여 둔 창을 떼면 원래 크기로
            if (iclamp(x - f.x - drag_x, -6, 6) == x - f.x - drag_x && iclamp(y - f.y - drag_y, -6, 6) == y - f.y - drag_y) return;
            drag_x = drag_x * w->before.w / f.w;
            f = w->before;
            w->snapped = w->maximized = false;
        }
        f.x = iclamp(x - drag_x, 90 - f.w, gfx_w - 90);
        f.y = iclamp(y - drag_y, 0, gfx_h - TASKBAR - 24);
    }
    if (memcmp(&f, &w->frame, sizeof f)) set_frame(w, f);
}

static void mouse_move(const struct input *in)
{
    int x = in->x, y = in->y, part = -1, edges = 0, shape = CURSOR_ARROW;
    gfx_cursor_move(x, y);
    if (dragged) { drag_to(x, y); return; }
    if (capture) { send(capture, at_client(capture, EV_MOVE, in)); return; }

    int pop = popup_at(x, y), task = task_at(x, y);
    bool over_popup = popup && rect_has(popup_rect(), x, y);
    struct window *w = over_popup || task >= 0 || y >= gfx_h - TASKBAR ? NULL : window_at(x, y, &part, &edges);

    set_hot(&pop_hot, pop, redraw_pop);
    if (task != task_hot) {
        damage_tip();
        set_hot(&task_hot, task, damage_task);
        damage_tip();
    }
    set_title_hot(w, title_down >= 0 && part != title_down ? -1 : part);
    set_hot(&desk_hot, w || over_popup ? -1 : desk_at(x, y), redraw_desk);

    if (hover && (hover != w || part != PART_CLIENT)) send(hover, (struct event){ .type = EV_LEAVE }), hover = NULL;
    if (w && part == PART_CLIENT) {
        hover = w;
        send(w, at_client(w, EV_MOVE, in));
        shape = w->cursor;
    } else if (part == PART_EDGE) {
        shape = edges == EDGE_R ? CURSOR_WE : edges == EDGE_B ? CURSOR_NS : CURSOR_NWSE;
    }
    gfx_cursor(shape);
}

static void mouse_down(const struct input *in)
{
    static u32 last_ms;
    static int last_x, last_y, last_b, clicks;
    int dx = in->x - last_x, dy = in->y - last_y;
    clicks = in->button == last_b && ticks_ms - last_ms < 500 && dx * dx + dy * dy < 64 ? clicks + 1 : 1;
    last_ms = ticks_ms, last_x = in->x, last_y = in->y, last_b = in->button;

    if (popup) {
        if (rect_has(popup_rect(), in->x, in->y)) { popup_click(popup_at(in->x, in->y)); return; }
        int was = popup, task = task_at(in->x, in->y);
        set_popup(POP_NONE);
        if ((was == POP_START && task == TASK_START) || (was == POP_CALENDAR && task == TASK_CLOCK)) return;
    }
    if (in->y >= gfx_h - TASKBAR) {
        int task = task_at(in->x, in->y);
        damage_tip();
        if (task == TASK_START) set_popup(POP_START);
        else if (task == TASK_CLOCK) set_popup(POP_CALENDAR);
        else if (task == TASK_IME) ime_commit(), ime_hangul = !ime_hangul, damage_task(TASK_IME);
        else if (task >= TASK_APPS) launch(app_list[task - TASK_APPS]);
        return;
    }

    int part = -1, edges = 0;
    struct window *w = window_at(in->x, in->y, &part, &edges);
    if (!w) {
        int item = desk_at(in->x, in->y);
        set_focus(NULL);
        set_hot(&desk_sel, item, redraw_desk);
        if (item >= 0 && clicks == 2 && in->button == BTN_LEFT) desk_open(item);
        return;
    }
    set_hot(&desk_sel, -1, redraw_desk);
    set_focus(w);
    if (part == PART_CLIENT) {
        struct event e = at_client(w, EV_DOWN, in);
        e.clicks = clicks;
        ime_commit();
        capture = w;
        send(w, e);
    } else if (in->button != BTN_LEFT) {
    } else if (part == PART_TITLE && clicks == 2) {
        toggle_max(w);
    } else if (part == PART_TITLE || part == PART_EDGE) {
        dragged = w;
        drag_edges = part == PART_EDGE ? edges : 0;
        drag_x = in->x - (drag_edges ? w->frame.w : w->frame.x);
        drag_y = in->y - (drag_edges ? w->frame.h : w->frame.y);
    } else {
        title_down = part;
        damage_title(w);
    }
}

static void mouse_up(const struct input *in)
{
    if (dragged) {
        struct window *w = dragged;
        dragged = NULL;
        int half = gfx_w / 2, h = gfx_h - TASKBAR;
        if (!drag_edges && w->app->min_w && !w->snapped) {               // 가장자리에 놓으면 붙이기
            if (in->y <= 0) snap(w, (rect){ 0, 0, gfx_w, h }, true);
            else if (in->x <= 0) snap(w, (rect){ 0, 0, half, h }, false);
            else if (in->x >= gfx_w - 1) snap(w, (rect){ half, 0, gfx_w - half, h }, false);
        }
    } else if (capture) {
        struct window *w = capture;
        if (in->button == BTN_LEFT || in->button == BTN_RIGHT) {
            capture = NULL;
            send(w, at_client(w, EV_UP, in));
        }
    } else if (title_down >= 0) {
        struct window *w = title_hot;
        int part = title_part == title_down ? title_down : -1;
        title_down = -1;
        if (w) damage_title(w);
        if (w && part == PART_CLOSE) ask_close(w);
        else if (w && part == PART_MAX) toggle_max(w);
        else if (w && part == PART_MIN) minimize(w);
    }
}

// ---------------------------------------------------------------- 키보드

static void key(const struct input *in)
{
    if (in->key == K_HANGUL) {
        ime_commit();
        if (focus) send(focus, (struct event){ .type = EV_PREEDIT });
        ime_hangul = !ime_hangul;
        damage_task(TASK_IME);
        return;
    }
    if (in->key == K_WIN) { set_popup(popup == POP_START ? POP_NONE : POP_START); return; }
    if (popup && in->key == K_ESC) { set_popup(POP_NONE); return; }
    if (in->mods & MOD_ALT && in->key == K_F4) { if (focus) ask_close(focus); return; }
    if (in->mods & MOD_ALT && in->key == K_TAB) {
        for (int i = nz - 2; i >= 0; i--)
            if (!z[i]->minimized) { set_focus(z[i]); break; }
        return;
    }
    struct window *w = focus;
    if (!w) return;
    bool typed = in->key >= 32 && in->key < 127 && !(in->mods & (MOD_CTRL | MOD_ALT));
    if (w->app->text_input) {
        if (typed && ime_hangul && in->base >= 'a' && in->base <= 'z') {
            u32 done = ime_feed(in->base, in->mods & MOD_SHIFT);
            if (done) send(w, (struct event){ .type = EV_CHAR, .ch = done });
            send(w, (struct event){ .type = EV_PREEDIT });
            return;
        }
        if (in->key == K_BACK && ime_backspace()) { send(w, (struct event){ .type = EV_PREEDIT }); return; }
        ime_commit();
    }
    if (typed) send(w, (struct event){ .type = EV_CHAR, .ch = in->key });
    else send(w, (struct event){ .type = EV_KEY, .key = in->key, .base = in->base, .mods = in->mods });
}

// ---------------------------------------------------------------- 메인 루프

static void tick(void)
{
    if (*notice && ticks_ms - notice_ms > 15000) wm_notice("");
    static u32 last_tick, last_clock;
    if (ticks_ms - last_tick >= 100) {
        last_tick = ticks_ms;
        for (int i = 0; i < nz; i++) send(z[i], (struct event){ .type = EV_TICK });
    }
    if (ticks_ms - last_clock >= 500) {
        last_clock = ticks_ms;
        struct datetime t;
        time_now(&t);
        if (t.min != now.min || t.hour != now.hour || t.day != now.day) now = t, damage_task(TASK_CLOCK);
    }
}

void wm_init(void)
{
    time_now(&now);
    random_seed(now.sec * 60 + now.min + ticks_ms);
    wm_theme_changed();
    gfx_cursor_move(mouse_x, mouse_y);
    gfx_cursor(CURSOR_ARROW);
}

void wm_step(void)
{
    struct input in;
    while (input_next(&in)) {
        if (in.type == IN_MOVE) mouse_move(&in);
        else if (in.type == IN_DOWN) mouse_down(&in);
        else if (in.type == IN_UP) mouse_up(&in);
        else if (in.type == IN_WHEEL && hover) send(hover, at_client(hover, EV_WHEEL, &in));
        else if (in.type == IN_KEY) key(&in);
        reap();
        if (in.type == IN_UP || in.type == IN_DOWN) {   // 창이 바뀌었을 수 있으니 마우스 아래를 다시 확인
            in.type = IN_MOVE;
            mouse_move(&in);
        }
    }
    tick();
    reap();
    render();
}
