// 파일
#include "../kernel/fs.h"
#include "../kernel/wm.h"

enum { HEAD = 34, ROW = 40, FOOT = 50 };
struct files { int sel, top; bool confirm; char target[NAME_MAX]; };

static int rows(const struct window *w) { return (w->h - HEAD - FOOT) / ROW; }

static int buttons(struct window *w, struct button *b)
{
    struct files *s = w->state;
    int y = w->h - FOOT + 10, x = w->w - 12;
    if (s->confirm) {
        b[1] = (struct button){ { x - 60, y, 60, 30 }, "취소", BTN_NORMAL };
        b[0] = (struct button){ { x - 126, y, 60, 30 }, "삭제", BTN_ACCENT };
        return 2;
    }
    b[0] = (struct button){ { x - 78, y, 78, 30 }, "새 메모", BTN_NORMAL };
    if (s->sel < 0) return 1;
    b[1] = (struct button){ { x - 144, y, 60, 30 }, "삭제", BTN_NORMAL };
    b[2] = (struct button){ { x - 210, y, 60, 30 }, "열기", BTN_NORMAL };
    return 3;
}

static void draw(struct window *w)
{
    struct files *s = w->state;
    char t[120];
    int size_x = w->w - 250, when_x = w->w - 160;
    if (s->sel >= fs_count) s->sel = fs_count - 1;
    gfx_fill(0, 0, w->w, w->h, WHITE);
    gfx_text(60, 7, "이름", FONT_UI, SUB);
    gfx_text(size_x, 7, "크기", FONT_UI, SUB);
    gfx_text(when_x, 7, "수정한 시간", FONT_UI, SUB);
    gfx_fill(0, HEAD - 1, w->w, 1, LINE);

    rect old = gfx_push_clip(0, HEAD, w->w, w->h - HEAD - FOOT);
    for (int i = s->top; i < fs_count && i <= s->top + rows(w); i++) {
        struct file *f = fs_files[i];
        int y = HEAD + (i - s->top) * ROW;
        if (i == s->sel) gfx_round(6, y + 2, w->w - 12, ROW - 4, 6, gfx_mix(WHITE, theme.accent, 36), 256);
        gfx_icon(18, y + 6, str_ends(f->name, ".pic") ? ICON_PICFILE : ICON_TEXTFILE, 28);
        gfx_text_fit(60, y + 10, size_x - 72, f->name, FONT_UI, INK);
        gfx_text(size_x, y + 10, ui_size(t, sizeof t, f->size), FONT_UI, SUB);
        fmt(t, sizeof t, "%d.%d.%d %d:%02d", f->when.year, f->when.mon, f->when.day, f->when.hour, f->when.min);
        gfx_text(when_x, y + 10, t, FONT_UI, SUB);
    }
    if (!fs_count) gfx_text_center(0, HEAD, w->w, 120, "파일이 없습니다. 새 메모를 만들어 보세요.", FONT_UI, SUB);
    gfx_pop_clip(old);

    int y = w->h - FOOT;
    gfx_fill(0, y, w->w, FOOT, s->confirm ? gfx_mix(WHITE, theme.accent, 24) : PANEL);
    gfx_fill(0, y, w->w, 1, LINE);
    struct button b[3];
    int nb = buttons(w, b);
    if (s->confirm) fmt(t, sizeof t, "'%s' 파일을 삭제할까요?", s->target);
    else fmt(t, sizeof t, "파일 %d개", fs_count);
    gfx_text_fit(18, y + 15, b[nb - 1].r.x - 30, t, FONT_UI, s->confirm ? INK : SUB);
    ui_buttons(w, b, nb);
}

static void select(struct window *w, int i)
{
    struct files *s = w->state;
    s->sel = fs_count ? iclamp(i, 0, fs_count - 1) : -1;
    s->confirm = false;
    if (s->sel >= 0 && s->sel < s->top) s->top = s->sel;
    if (s->sel >= s->top + rows(w)) s->top = s->sel - rows(w) + 1;
    wm_redraw(w);
}

static void ask_delete(struct window *w)
{
    struct files *s = w->state;
    if (s->sel < 0) return;
    strcopy(s->target, fs_files[s->sel]->name, NAME_MAX);
    s->confirm = true;
    w->hot = w->down = -1;
    wm_redraw(w);
}

static void event(struct window *w, const struct event *e)
{
    extern const struct app app_notepad;
    struct files *s = w->state;
    struct button b[3];
    int hit = ui_buttons_event(w, b, buttons(w, b), e);
    if (hit >= 0) {
        if (s->confirm) {
            if (hit == 0) fs_delete(s->target);
            select(w, s->sel);
        } else if (hit == 0) wm_open(&app_notepad, "");
        else if (hit == 1) ask_delete(w);
        else wm_open_file(fs_files[s->sel]->name);
        return;
    }
    if (e->type == EV_DOWN && e->y >= HEAD && e->y < w->h - FOOT) {
        int i = s->top + (e->y - HEAD) / ROW;
        if (i >= fs_count) { s->sel = -1; s->confirm = false; wm_redraw(w); return; }
        select(w, i);
        if (e->clicks == 2) wm_open_file(fs_files[i]->name);
    } else if (e->type == EV_WHEEL) {
        s->top = iclamp(s->top + e->wheel, 0, imax(0, fs_count - rows(w)));
        wm_redraw(w);
    } else if (e->type == EV_KEY) {
        if (e->key == K_UP) select(w, s->sel - 1);
        if (e->key == K_DOWN) select(w, s->sel + 1);
        if (e->key == K_DEL) ask_delete(w);
        if (e->key == K_ESC) select(w, s->sel);
        if (e->key == K_ENTER && s->sel >= 0 && !s->confirm) wm_open_file(fs_files[s->sel]->name);
    }
}

static bool open(struct window *w, const char *arg)
{
    ((struct files *)w->state)->sel = -1;
    return true;
}

const struct app app_files = {
    .name = "파일", .id = "files", .icon = ICON_FILES,
    .w = 600, .h = 380, .min_w = 460, .min_h = 200, .state_size = sizeof(struct files),
    .open = open, .draw = draw, .event = event,
};
