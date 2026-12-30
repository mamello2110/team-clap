// 설정과 시스템 정보
#include "../kernel/wm.h"

static const struct { const char *name; u32 color; } accents[] = {
    { "주황", 0xFF5B2E }, { "노랑", 0xE0A100 }, { "초록", 0x1FA971 },
    { "파랑", 0x2E7BFF }, { "보라", 0x8B5CF6 }, { "분홍", 0xF0468A },
};
struct settings { char cpu[52]; u32 shown; int hot; };

static rect swatch(int i) { return (rect){ 24 + i * 64, 54, 56, 66 }; }

static void buttons(struct button *b)
{
    b[0] = (struct button){ { 24, 172, 84, 32 }, "가운데", theme.taskbar_left ? BTN_NORMAL : BTN_ON };
    b[1] = (struct button){ { 114, 172, 84, 32 }, "왼쪽", theme.taskbar_left ? BTN_ON : BTN_NORMAL };
    b[2] = (struct button){ { 238, 172, 78, 32 }, "켜기", theme.still ? BTN_NORMAL : BTN_ON };
    b[3] = (struct button){ { 322, 172, 78, 32 }, "끄기", theme.still ? BTN_ON : BTN_NORMAL };
}

static void row(int y, const char *name, const char *value, int width)
{
    gfx_text(24, y, name, FONT_UI, SUB);
    gfx_text_fit(124, y, width - 148, value, FONT_UI, INK);
}

static void draw(struct window *w)
{
    struct settings *s = w->state;
    struct button b[4];
    char t[64];
    gfx_fill(0, 0, w->w, w->h, WHITE);
    gfx_text(24, 22, "강조 색", FONT_BOLD, INK);
    for (int i = 0; i < COUNT(accents); i++) {
        rect r = swatch(i);
        bool on = accents[i].color == theme.accent;
        if (on || s->hot == i) gfx_round(r.x, r.y, r.w, r.h, 8, on ? 0xE9E9E5 : PANEL, 256);
        gfx_round(r.x + 13, r.y + 8, 30, 30, 15, accents[i].color, 256);
        if (on) {
            gfx_stroke((r.x + 22) * 16, (r.y + 23) * 16, (r.x + 27) * 16, (r.y + 28) * 16, 36, WHITE);
            gfx_stroke((r.x + 27) * 16, (r.y + 28) * 16, (r.x + 35) * 16, (r.y + 18) * 16, 36, WHITE);
        }
        gfx_text_center(r.x, r.y + 42, r.w, 20, accents[i].name, FONT_UI, INK);
    }
    gfx_text(24, 142, "작업표시줄 아이콘 위치", FONT_BOLD, INK);
    gfx_text(238, 142, "동작 애니메이션", FONT_BOLD, INK);
    buttons(b);
    ui_buttons(w, b, 4);

    gfx_fill(24, 226, w->w - 48, 1, LINE);
    gfx_text(24, 244, "시스템 정보", FONT_BOLD, INK);
    row(274, "버전", "SonogonOS 1.1", w->w);
    row(300, "CPU", s->cpu, w->w);
    fmt(t, sizeof t, "%dMB 중 %dMB 사용", (int)(mem_total_kb / 1024), (int)(mem_used_kb() / 1024));
    row(326, "메모리", t, w->w);
    fmt(t, sizeof t, "%d × %d", gfx_w, gfx_h);
    row(352, "화면", t, w->w);
    u32 sec = ticks_ms / 1000;
    if (sec < 60) fmt(t, sizeof t, "%d초", (int)sec);
    else if (sec < 3600) fmt(t, sizeof t, "%d분 %d초", (int)(sec / 60), (int)(sec % 60));
    else fmt(t, sizeof t, "%d시간 %d분", (int)(sec / 3600), (int)(sec / 60 % 60));
    row(378, "켜진 시간", t, w->w);
}

static void event(struct window *w, const struct event *e)
{
    struct settings *s = w->state;
    struct button b[4];
    buttons(b);
    int hit = ui_buttons_event(w, b, 4, e);
    if (hit == 0 || hit == 1) theme.taskbar_left = hit, wm_theme_changed();
    if (hit >= 2) theme.still = hit == 3, wm_redraw(w);
    if (e->type == EV_TICK && ticks_ms / 1000 != s->shown) {
        s->shown = ticks_ms / 1000;
        wm_redraw_part(w, 124, 326, w->w - 124, 76);
    }
    if (e->type != EV_MOVE && e->type != EV_DOWN && e->type != EV_LEAVE) return;
    int at = -1;
    for (int i = 0; i < COUNT(accents) && e->type != EV_LEAVE; i++) if (rect_has(swatch(i), e->x, e->y)) at = i;
    if (at != s->hot) s->hot = at, wm_redraw_part(w, 0, 50, w->w, 76);
    if (e->type == EV_DOWN && at >= 0) theme.accent = accents[at].color, wm_theme_changed();
}

static bool open(struct window *w, const char *arg)
{
    struct settings *s = w->state;
    s->hot = -1;
    cpu_name(s->cpu, sizeof s->cpu);
    return true;
}

const struct app app_settings = {
    .name = "설정", .id = "settings", .icon = ICON_SETTINGS,
    .w = 424, .h = 420, .state_size = sizeof(struct settings),
    .open = open, .draw = draw, .event = event,
};
