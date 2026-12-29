// 그림판
#include "../kernel/fs.h"
#include "../kernel/wm.h"

enum { CW = 640, CH = 400, BAR = 52, UNDO_MAX = 5, COLORS = 11 };
static const u32 palette[COLORS] = {
    0x111111, 0x8A8A84, 0xE5341D, 0xFF5B2E, 0xF2B705, 0x1FA971, 0x2E7BFF, 0x8B5CF6, 0xF0468A, 0x8B5A33, 0xFFFFFF,
};
static const int sizes[3] = { 3, 8, 20 };            // 붓 지름

struct paint {
    u32 canvas[CW * CH], base[CW * CH];              // base = 이번 획을 긋기 전
    u8 cover[CW * CH];                               // 이번 획이 덮은 정도 (0~64)
    u32 *undo[UNDO_MAX];
    int undos, color, size, last_x, last_y;
    bool drawing, modified, asking, close_after;
};

static void segment(struct window *w, int x0, int y0, int x1, int y1)
{
    struct paint *p = w->state;
    int half = sizes[p->size] * 8;                   // 1/16 픽셀
    x0 *= 16, y0 *= 16, x1 *= 16, y1 *= 16;
    int dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy, down = 0;
    while (len2 >> down > 1 << 20) down++;           // 아래 곱셈이 32비트를 넘지 않게
    int ax = iclamp((imin(x0, x1) - half) / 16 - 2, 0, CW - 1), bx = iclamp((imax(x0, x1) + half) / 16 + 2, 0, CW - 1);
    int ay = iclamp((imin(y0, y1) - half) / 16 - 2, 0, CH - 1), by = iclamp((imax(y0, y1) + half) / 16 + 2, 0, CH - 1);
    for (int y = ay; y <= by; y++)
        for (int x = ax; x <= bx; x++) {
            int px = x * 16 - x0, py = y * 16 - y0;
            int t = len2 ? (iclamp(px * dx + py * dy, 0, len2) >> down) * 1024 / (len2 >> down) : 0;
            int ex = px - dx * t / 1024, ey = py - dy * t / 1024, d2 = ex * ex + ey * ey;
            if (d2 > (half + 8) * (half + 8)) continue;
            int c = iclamp(half * 4 + 32 - (int)isqrt(d2 * 16), 0, 64);
            int i = y * CW + x;
            if (c <= p->cover[i]) continue;
            p->cover[i] = c;
            p->canvas[i] = gfx_mix(p->base[i], palette[p->color], c * 4);
        }
    wm_redraw_part(w, ax, BAR + ay, bx - ax + 1, by - ay + 1);
}

static void remember(struct paint *p)
{
    u32 *copy = kmalloc(sizeof p->canvas);
    if (!copy) return;
    memcpy(copy, p->canvas, sizeof p->canvas);
    if (p->undos == UNDO_MAX) {
        kfree(p->undo[0]);
        memmove(p->undo, p->undo + 1, (UNDO_MAX - 1) * sizeof *p->undo);
        p->undos--;
    }
    p->undo[p->undos++] = copy;
}

static void retitle(struct window *w)
{
    struct paint *p = w->state;
    char t[96];
    fmt(t, sizeof t, "%s%s - 그림판", p->modified ? "*" : "", *w->doc ? w->doc : "제목 없음");
    wm_title(w, t);
}

// 파일 형식: "SPIC" + (같은 색이 이어진 수 u16, 색 3바이트)의 반복
static bool save(struct window *w)
{
    struct paint *p = w->state;
    if (!*w->doc) {
        int n = 1;
        do fmt(w->doc, sizeof w->doc, "그림 %d.pic", n++); while (fs_find(w->doc));
    }
    u32 cap = 4 + CW * CH * 5, n = 4;
    u8 *buf = kmalloc(cap);
    if (!buf) return false;
    memcpy(buf, "SPIC", 4);
    for (int i = 0, run; i < CW * CH; i += run) {
        for (run = 1; i + run < CW * CH && run < 65535 && p->canvas[i + run] == p->canvas[i];) run++;
        u32 c = p->canvas[i];
        u8 out[5] = { run, run >> 8, c, c >> 8, c >> 16 };
        memcpy(buf + n, out, 5);
        n += 5;
    }
    bool ok = fs_write(w->doc, buf, n);
    kfree(buf);
    if (!ok) return false;
    p->modified = p->asking = false;
    retitle(w);
    wm_redraw(w);
    if (p->close_after) wm_close(w);
    return true;
}

static bool load(struct paint *p, const struct file *f)
{
    if (f->size < 4 || memcmp(f->data, "SPIC", 4)) return false;
    int at = 0;
    for (u32 i = 4; i + 5 <= f->size; i += 5) {
        const u8 *r = f->data + i;
        for (int run = r[0] | r[1] << 8; run && at < CW * CH; run--) p->canvas[at++] = r[2] | r[3] << 8 | r[4] << 16;
    }
    return at == CW * CH;
}

static rect swatch(int i) { return (rect){ 12 + i * 27, 14, 24, 24 }; }
static rect brush(int i) { return (rect){ 316 + i * 34, 11, 30, 30 }; }

static int buttons(struct window *w, struct button *b)
{
    struct paint *p = w->state;
    int x = w->w - 10;
    if (p->asking) {
        b[2] = (struct button){ { x - 56, 11, 56, 30 }, "취소", BTN_NORMAL };
        b[1] = (struct button){ { x - 152, 11, 90, 30 }, "저장 안 함", BTN_NORMAL };
        b[0] = (struct button){ { x - 214, 11, 56, 30 }, "저장", BTN_ACCENT };
        return 3;
    }
    b[0] = (struct button){ { x - 54, 11, 54, 30 }, "저장", BTN_ACCENT };
    b[1] = (struct button){ { x - 116, 11, 56, 30 }, "지우기", BTN_NORMAL };
    b[2] = (struct button){ { x - 194, 11, 72, 30 }, "되돌리기", BTN_NORMAL };
    return 3;
}

static void draw(struct window *w)
{
    struct paint *p = w->state;
    struct button b[3];
    gfx_fill(0, 0, w->w, BAR, p->asking ? gfx_mix(WHITE, theme.accent, 24) : PANEL);
    gfx_fill(0, BAR - 1, w->w, 1, LINE);
    gfx_fill(0, BAR, w->w, w->h - BAR, WHITE);
    if (p->asking) gfx_text(16, 16, "변경한 그림을 저장할까요?", FONT_UI, INK);
    else {
        for (int i = 0; i < COLORS; i++) {
            rect r = swatch(i);
            bool on = i == p->color;
            if (on) gfx_round(r.x - 1, r.y - 1, 26, 26, 13, INK, 256), gfx_round(r.x + 1, r.y + 1, 22, 22, 11, PANEL, 256);
            gfx_round(r.x + 3, r.y + 3, 18, 18, 9, i == COLORS - 1 ? 0xBDBDB6 : palette[i], 256);
            if (i == COLORS - 1) gfx_round(r.x + 4, r.y + 4, 16, 16, 8, WHITE, 256);
        }
        for (int i = 0; i < 3; i++) {
            rect r = brush(i);
            int d = imin(sizes[i], 18);
            if (i == p->size) gfx_round(r.x, r.y, r.w, r.h, 6, 0xD9D9D3, 256);
            gfx_round(r.x + (30 - d) / 2, r.y + (30 - d) / 2, d, d, d / 2, INK, 256);
        }
    }
    ui_buttons(w, b, buttons(w, b));
    gfx_pixels(0, BAR, CW, CH, p->canvas);
}

static void event(struct window *w, const struct event *e)
{
    struct paint *p = w->state;
    struct button b[3];
    int hit = p->drawing ? -1 : ui_buttons_event(w, b, buttons(w, b), e);
    bool undo = hit == 2 && !p->asking;
    if (e->type == EV_KEY && e->mods & MOD_CTRL) {
        if (e->base == 's') save(w);
        if (e->base == 'z') undo = true;
    }
    if (p->asking) {
        if (hit == 0) p->close_after = true, save(w);
        if (hit == 1) wm_close(w);
        if (hit == 2 || (e->type == EV_KEY && e->key == K_ESC)) p->asking = p->close_after = false, wm_redraw(w);
        return;
    }
    if (hit == 0) save(w);
    if (hit == 1) {
        remember(p);
        for (int i = 0; i < CW * CH; i++) p->canvas[i] = WHITE;
        p->modified = true;
        retitle(w);
        wm_redraw(w);
    }
    if (undo && p->undos && !p->drawing) {
        memcpy(p->canvas, p->undo[--p->undos], sizeof p->canvas);
        kfree(p->undo[p->undos]);
        p->modified = true;
        retitle(w);
        wm_redraw(w);
    }

    if (e->type == EV_DOWN && e->button == BTN_LEFT && e->y < BAR) {
        for (int i = 0; i < COLORS; i++) if (rect_has(swatch(i), e->x, e->y)) p->color = i;
        for (int i = 0; i < 3; i++) if (rect_has(brush(i), e->x, e->y)) p->size = i;
        wm_redraw_part(w, 0, 0, w->w, BAR);
    } else if (e->type == EV_DOWN && e->button == BTN_LEFT) {
        remember(p);
        memcpy(p->base, p->canvas, sizeof p->canvas);
        memset(p->cover, 0, sizeof p->cover);
        p->drawing = p->modified = true;
        p->last_x = e->x;
        p->last_y = e->y - BAR;
        segment(w, p->last_x, p->last_y, p->last_x, p->last_y);
        retitle(w);
    } else if (e->type == EV_MOVE && p->drawing) {
        int x = iclamp(e->x, -40, CW + 40), y = iclamp(e->y - BAR, -40, CH + 40);
        segment(w, p->last_x, p->last_y, x, y);
        p->last_x = x;
        p->last_y = y;
    } else if (e->type == EV_UP) p->drawing = false;
}

static bool open(struct window *w, const char *arg)
{
    struct paint *p = w->state;
    struct file *f = fs_find(arg);
    for (int i = 0; i < CW * CH; i++) p->canvas[i] = WHITE;
    p->color = 3;
    p->size = 1;
    if (f && load(p, f)) strcopy(w->doc, arg, sizeof w->doc);
    retitle(w);
    return true;
}

static bool can_close(struct window *w)
{
    struct paint *p = w->state;
    if (!p->modified) return true;
    p->asking = true;
    w->hot = w->down = -1;
    wm_redraw(w);
    return false;
}

static void closed(struct window *w)
{
    struct paint *p = w->state;
    for (int i = 0; i < p->undos; i++) kfree(p->undo[i]);
}

const struct app app_paint = {
    .name = "그림판", .id = "paint", .icon = ICON_PAINT,
    .w = CW, .h = CH + BAR, .state_size = sizeof(struct paint),
    .open = open, .draw = draw, .event = event, .can_close = can_close, .closed = closed,
};
