#include "wm.h"

void ui_buttons(struct window *w, const struct button *b, int n)
{
    for (int i = 0; i < n; i++, b++) {
        if (!b->r.w) continue;
        bool hot = w->hot == i, down = hot && w->down == i;
        u32 back = b->style == BTN_ACCENT ? theme.accent : b->style == BTN_ON ? 0x33332F : 0xE9E9E5;
        u32 ink = b->style == BTN_ACCENT || b->style == BTN_ON ? WHITE : INK;
        u32 a = b->style == BTN_FLAT && !hot ? 0 : 256;
        if (hot) back = gfx_mix(back, 0, down ? 44 : 20);
        if (a) gfx_round(b->r.x, b->r.y, b->r.w, b->r.h, 6, back, a);
        gfx_text_center(b->r.x, b->r.y, b->r.w, b->r.h, b->label, FONT_UI, ink);
    }
}

int ui_buttons_event(struct window *w, const struct button *b, int n, const struct event *e)
{
    if (e->type != EV_MOVE && e->type != EV_DOWN && e->type != EV_UP && e->type != EV_LEAVE) return -1;
    int at = -1, hit = -1, old_hot = w->hot, old_down = w->down;
    for (int i = 0; i < n && e->type != EV_LEAVE; i++)
        if (rect_has(b[i].r, e->x, e->y)) at = i;
    w->hot = at;
    if (e->type == EV_DOWN && e->button == BTN_LEFT) w->down = at;
    if (e->type == EV_UP && e->button == BTN_LEFT) {
        if (at >= 0 && w->down == at) hit = at;
        w->down = -1;
    }
    if (w->hot != old_hot || w->down != old_down)
        for (int i = 0; i < n; i++)
            if (i == old_hot || i == w->hot || i == old_down || i == w->down)
                wm_redraw_part(w, b[i].r.x, b[i].r.y, b[i].r.w, b[i].r.h);
    return hit;
}

void ui_field_set(struct field *f, const char *s)
{
    f->len = f->cur = utf8_to_u16(f->text, COUNT(f->text), s, strlen(s));
}

void ui_field_get(const struct field *f, char *out, int cap) { utf8_from_u16(out, cap, f->text, f->len); }

void ui_field(struct window *w, const struct field *f, rect r, bool active)
{
    gfx_round_frame(r.x, r.y, r.w, r.h, 6, active ? theme.accent : LINE, WHITE);
    rect old = gfx_push_clip(r.x + 6, r.y, r.w - 12, r.h);
    u32 pre = active && wm_focused(w) ? ime_preedit() : 0;
    int y = r.y + (r.h - LINE_UI) / 2, before = 0;
    for (int i = 0; i < f->cur; i++) before += gfx_char_w(f->text[i], FONT_UI);
    int x = r.x + 9 - imax(0, before + 24 - (r.w - 18));       // 길면 커서가 보이게 밀기
    for (int i = 0; i <= f->len; i++) {
        if (i == f->cur) {
            if (pre) {
                int pw = gfx_char_w(pre, FONT_UI);
                gfx_fill(x, y + LINE_UI - 2, pw, 1, INK);
                x += gfx_char(x, y, pre, FONT_UI, INK);
            }
            if (active && wm_focused(w)) gfx_fill(x, y + 1, 1, LINE_UI - 2, INK);
        }
        if (i < f->len) x += gfx_char(x, y, f->text[i], FONT_UI, INK);
    }
    gfx_pop_clip(old);
}

bool ui_field_event(struct field *f, const struct event *e)
{
    if (e->type == EV_PREEDIT) return true;
    if (e->type == EV_CHAR) {
        if (f->len == COUNT(f->text)) return true;
        memmove(f->text + f->cur + 1, f->text + f->cur, (f->len - f->cur) * 2);
        f->text[f->cur++] = e->ch;
        f->len++;
        return true;
    }
    if (e->type != EV_KEY) return false;
    switch (e->key) {
    case K_LEFT: f->cur = imax(0, f->cur - 1); return true;
    case K_RIGHT: f->cur = imin(f->len, f->cur + 1); return true;
    case K_HOME: f->cur = 0; return true;
    case K_END: f->cur = f->len; return true;
    case K_BACK:
        if (!f->cur) return true;
        f->cur--;                                    // 이어서 지우기
        __attribute__((fallthrough));
    case K_DEL:
        if (f->cur < f->len) {
            memmove(f->text + f->cur, f->text + f->cur + 1, (f->len - f->cur - 1) * 2);
            f->len--;
        }
        return true;
    }
    return false;
}

const char *ui_size(char *buf, int cap, u32 n)
{
    if (n < 1024) fmt(buf, cap, "%d바이트", n);
    else fmt(buf, cap, "%d.%dKB", n / 1024, n % 1024 * 10 / 1024);
    return buf;
}

void ui_full_message(const char *title, const char *line1, const char *line2)
{
    gfx_target(NULL, (rect){ 0 });                   // 다른 곳에 그리던 중에 멈췄을 수도 있음
    gfx_fill(0, 0, gfx_w, gfx_h, 0x111111);
    int x = gfx_w / 8, y = gfx_h / 3;
    gfx_fill(x, y, 56, 6, 0xFF5B2E);
    gfx_text(x, y + 28, title, FONT_BOLD, 0xFFFFFF);
    gfx_text(x, y + 60, line1, FONT_UI, 0xC9C9C4);
    gfx_text(x, y + 84, line2, FONT_UI, 0xC9C9C4);
    gfx_cursor(CURSOR_NONE);
    gfx_present(0, 0, gfx_w, gfx_h);
}
