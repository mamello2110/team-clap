#include "gfx.h"
#include "sys.h"

extern const u8 hangul_bits[], glyph_bits[];
extern const u32 icon_bits[];
extern const struct font fonts[];
extern const struct icon_ref icon_refs[];

enum { MAX_R = 24, SHADOW = 22, LINE_MAX = 4096 };

int gfx_w, gfx_h;
static u32 *back, *paper;
static u32 *out;                                     // 지금 그리는 곳. 화면 좌표 (x, y)는 out[y * out_w + x]
static int out_w;
static rect bounds, clip;                            // 화면 좌표
static int ox, oy;

static u8 round_cov[MAX_R + 1][MAX_R][MAX_R];        // 둥근 모서리의 픽셀별 진하기
static u8 shadow_a[SHADOW + 1][SHADOW + 1];
static u16 ascii_at[4][128];
static u32 corner_px[4][CORNER * CORNER];

rect rect_and(rect a, rect b)
{
    int x = imax(a.x, b.x), y = imax(a.y, b.y);
    int w = imin(a.x + a.w, b.x + b.w) - x, h = imin(a.y + a.h, b.y + b.h) - y;
    return w > 0 && h > 0 ? (rect){ x, y, w, h } : (rect){ 0, 0, 0, 0 };
}

rect rect_or(rect a, rect b)
{
    if (!a.w) return b;
    if (!b.w) return a;
    int x = imin(a.x, b.x), y = imin(a.y, b.y);
    return (rect){ x, y, imax(a.x + a.w, b.x + b.w) - x, imax(a.y + a.h, b.y + b.h) - y };
}

bool gfx_init(int w, int h)
{
    for (int r = 1; r <= MAX_R; r++)                 // 한 픽셀을 8x8로 나눠 원 안쪽 비율을 셈
        for (int y = 0; y < r; y++)
            for (int x = 0; x < r; x++) {
                int in = 0;
                for (int s = 0; s < 64; s++) {
                    int dx = r * 16 - (x * 16 + (s & 7) * 2 + 1), dy = r * 16 - (y * 16 + (s >> 3) * 2 + 1);
                    in += dx * dx + dy * dy <= r * r * 256;
                }
                round_cov[r][y][x] = in * 255 / 64;
            }
    for (int y = 0; y <= SHADOW; y++)
        for (int x = 0; x <= SHADOW; x++) {
            int d = isqrt((x * x + y * y) * 256), left = SHADOW * 16 - d;
            shadow_a[y][x] = left > 0 ? 92 * left / (SHADOW * 16) * left / (SHADOW * 16) : 0;
        }
    for (int f = 0; f < 4; f++)
        for (int i = 0; i < fonts[f].count; i++)
            if (fonts[f].glyphs[i].cp < 128) ascii_at[f][fonts[f].glyphs[i].cp] = i + 1;
    return gfx_resize(w, h);
}

bool gfx_resize(int w, int h)
{
    u32 *b = kmalloc(w * h * 4), *p = kmalloc(w * h * 4);
    if (!b || !p) { kfree(b); kfree(p); return false; }
    kfree(back);
    kfree(paper);
    back = b;
    paper = p;
    gfx_w = w;
    gfx_h = h;
    gfx_target(NULL, clip);
    return true;
}

void gfx_view(rect c, int x, int y)
{
    clip = rect_and(c, bounds);
    ox = x;
    oy = y;
}
void gfx_unclip(void) { gfx_view(bounds, 0, 0); }

void gfx_target(u32 *px, rect area)
{
    bounds = px ? area : (rect){ 0, 0, gfx_w, gfx_h };
    out_w = bounds.w;
    out = (px ? px : back) - (bounds.y * out_w + bounds.x);
    gfx_unclip();
}

rect gfx_push_clip(int x, int y, int w, int h)
{
    rect old = clip;
    clip = rect_and(clip, (rect){ x + ox, y + oy, w, h });
    return old;
}
void gfx_pop_clip(rect old) { clip = old; }

// ---------------------------------------------------------------- 도형

static inline u32 mix(u32 d, u32 s, u32 a)
{
    u32 rb = d & 0xFF00FF, g = d & 0x00FF00;
    rb += ((s & 0xFF00FF) - rb) * a >> 8;
    g += ((s & 0x00FF00) - g) * a >> 8;
    return (rb & 0xFF00FF) | (g & 0x00FF00);
}
static inline u32 up256(u32 a) { return a + (a >> 7); }   // 0~255 -> 0~256
u32 gfx_mix(u32 d, u32 s, u32 a) { return mix(d, s, a); }

static inline void put(int x, int y, u32 color, u32 a)    // 화면 좌표, 범위 검사 포함
{
    if (x < clip.x || y < clip.y || x >= clip.x + clip.w || y >= clip.y + clip.h) return;
    u32 *p = out + y * out_w + x;
    *p = a >= 256 ? color : mix(*p, color, a);
}

void gfx_blend(int x, int y, int w, int h, u32 color, u32 a)
{
    rect r = rect_and(clip, (rect){ x + ox, y + oy, w, h });
    for (int j = 0; j < r.h; j++) {
        u32 *p = out + (r.y + j) * out_w + r.x;
        if (a >= 256) for (int i = 0; i < r.w; i++) p[i] = color;
        else for (int i = 0; i < r.w; i++) p[i] = mix(p[i], color, a);
    }
}
void gfx_fill(int x, int y, int w, int h, u32 color) { gfx_blend(x, y, w, h, color, 256); }

void gfx_frame(int x, int y, int w, int h, u32 c)
{
    gfx_fill(x, y, w, 1, c);
    gfx_fill(x, y + h - 1, w, 1, c);
    gfx_fill(x, y + 1, 1, h - 2, c);
    gfx_fill(x + w - 1, y + 1, 1, h - 2, c);
}

void gfx_round(int x, int y, int w, int h, int r, u32 color, u32 a)
{
    r = iclamp(r, 0, imin(MAX_R, imin(w, h) / 2));
    gfx_blend(x, y + r, w, h - 2 * r, color, a);
    if (!r) return;
    gfx_blend(x + r, y, w - 2 * r, r, color, a);
    gfx_blend(x + r, y + h - r, w - 2 * r, r, color, a);
    x += ox;
    y += oy;
    for (int j = 0; j < r; j++)
        for (int i = 0; i < r; i++) {
            u32 c = up256(round_cov[r][j][i]) * a >> 8;
            if (!c) continue;
            put(x + i, y + j, color, c);
            put(x + w - 1 - i, y + j, color, c);
            put(x + i, y + h - 1 - j, color, c);
            put(x + w - 1 - i, y + h - 1 - j, color, c);
        }
}

void gfx_round_frame(int x, int y, int w, int h, int r, u32 border, u32 inside)
{
    gfx_round(x, y, w, h, r, border, 256);
    gfx_round(x + 1, y + 1, w - 2, h - 2, r - 1, inside, 256);
}

void gfx_stroke(int x0, int y0, int x1, int y1, int width, u32 color)
{
    int half = width / 2, dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
    int ax = (imin(x0, x1) - half) / 16 - 1, bx = (imax(x0, x1) + half) / 16 + 1;
    int ay = (imin(y0, y1) - half) / 16 - 1, by = (imax(y0, y1) + half) / 16 + 1;
    for (int y = ay; y <= by; y++)
        for (int x = ax; x <= bx; x++) {
            int px = x * 16 + 8 - x0, py = y * 16 + 8 - y0;
            int t = len2 ? iclamp((px * dx + py * dy) * 64 / len2, 0, 64) : 0;
            int ex = px * 4 - dx * t / 16, ey = py * 4 - dy * t / 16;      // 1/64 픽셀
            int cov = half * 4 + 32 - (int)isqrt(ex * ex + ey * ey);
            if (cov > 0) put(x + ox, y + oy, color, imin(cov, 64) * 4);
        }
}

static void blit_argb(int x, int y, int size, const u32 *px)
{
    for (int j = 0; j < size; j++)
        for (int i = 0; i < size; i++, px++)
            if (*px >> 24) put(x + i, y + j, *px & 0xFFFFFF, up256(*px >> 24));
}

static const u32 *find_icon(int icon, int size)
{
    const struct icon_ref *r = icon_refs;
    while (r->id >= 0 && !(r->id == icon && r->size == size)) r++;
    return r->id < 0 ? NULL : icon_bits + r->off;
}

void gfx_icon(int x, int y, int icon, int size)
{
    const u32 *px = find_icon(icon, size);
    if (px) blit_argb(x + ox, y + oy, size, px);
}

void gfx_pixels(int x, int y, int w, int h, const u32 *px)
{
    rect r = rect_and(clip, (rect){ x + ox, y + oy, w, h });
    for (int j = 0; j < r.h; j++)
        memcpy(out + (r.y + j) * out_w + r.x, px + (r.y + j - y - oy) * w + r.x - x - ox, r.w * 4);
}

// ---------------------------------------------------------------- 글자

static const struct glyph *find_glyph(u32 cp, int font)
{
    const struct font *f = &fonts[font];
    if (cp < 128) return ascii_at[font][cp] ? &f->glyphs[ascii_at[font][cp] - 1] : NULL;
    int lo = 0, hi = f->count - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (f->glyphs[m].cp == cp) return &f->glyphs[m];
        if (f->glyphs[m].cp < cp) lo = m + 1;
        else hi = m - 1;
    }
    return NULL;
}

static void draw_bits(int x, int y, int w, int h, const u8 *bits, int bpp, u32 color)
{
    static const u16 a2[] = { 0, 85, 171, 256 };
    if (x >= clip.x + clip.w || y >= clip.y + clip.h || x + w <= clip.x || y + h <= clip.y) return;
    u32 at = 0;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++, at += bpp) {
            u32 v = bits[at >> 3] >> (8 - bpp - (at & 7)) & ((1 << bpp) - 1);
            if (v) put(x + i, y + j, color, bpp == 2 ? a2[v] : v * 17 + (v >> 3));
        }
}

static bool is_syllable(u32 cp) { return cp >= 0xAC00 && cp <= 0xD7A3; }
static bool is_wide(u32 cp) { return is_syllable(cp) || (cp >= 0x3131 && cp <= 0x3163); }

int gfx_char_w(u32 cp, int font)
{
    if (font == FONT_MONO) return is_wide(cp) ? 16 : 8;
    const struct glyph *g = find_glyph(cp, font);
    if (g) return g->adv;
    if (is_syllable(cp)) return HANGUL_ADV;
    g = find_glyph(cp, FONT_UI);
    return g ? g->adv : 9;
}

int gfx_char(int x, int y, u32 cp, int font, u32 color)
{
    int adv = gfx_char_w(cp, font), sx = x + ox, sy = y + oy;
    const struct glyph *g = find_glyph(cp, font);
    if (!g && is_syllable(cp)) {
        if (font == FONT_MONO) sx++, sy--;
        draw_bits(sx + HANGUL_X, sy + HANGUL_Y, HANGUL_W, HANGUL_H, hangul_bits + (cp - 0xAC00) * HANGUL_BYTES, 2, color);
        return adv;
    }
    if (!g && (g = find_glyph(cp, FONT_UI)) && font == FONT_MONO) sx += (adv - g->adv) / 2, sy--;
    if (g) draw_bits(sx + g->x, sy + g->y, g->w, g->h, glyph_bits + g->off, 4, color);
    else if (cp > 32) gfx_frame(x + 1, y + 4, adv - 2, 11, color);    // 글꼴에 없는 글자
    return adv;
}

int gfx_text(int x, int y, const char *s, int font, u32 color)
{
    int x0 = x;
    for (u32 c; (c = utf8_next(&s));) x += gfx_char(x, y, c, font, color);
    return x - x0;
}

int gfx_text_w(const char *s, int font)
{
    int w = 0;
    for (u32 c; (c = utf8_next(&s));) w += gfx_char_w(c, font);
    return w;
}

void gfx_text_fit(int x, int y, int max_w, const char *s, int font, u32 color)
{
    if (gfx_text_w(s, font) <= max_w) { gfx_text(x, y, s, font, color); return; }
    int end = x + max_w - gfx_char_w(0x2026, font);
    for (u32 c; (c = utf8_next(&s)) && x + gfx_char_w(c, font) <= end;) x += gfx_char(x, y, c, font, color);
    gfx_char(x, y, 0x2026, font, color);
}

void gfx_text_center(int x, int y, int w, int h, const char *s, int font, u32 color)
{
    gfx_text(x + (w - gfx_text_w(s, font)) / 2, y + (h - fonts[font].line) / 2, s, font, color);
}

// ---------------------------------------------------------------- 창 효과

void gfx_shadow(rect w, u32 alpha)
{
    rect s = { w.x, w.y + 7, w.w, w.h };
    rect all = rect_and(clip, (rect){ s.x - SHADOW, s.y - SHADOW, s.w + 2 * SHADOW, s.h + 2 * SHADOW });
    int round = alpha < 256 ? 0 : CORNER;            // 비치는 창 아래에는 그림자가 보이지 않게
    for (int y = all.y; y < all.y + all.h; y++) {
        int dy = y < s.y ? s.y - y : y >= s.y + s.h ? y - (s.y + s.h - 1) : 0;
        bool beside = y >= w.y + round && y < w.y + w.h - round;
        for (int x = all.x; x < all.x + all.w; x++) {
            if (beside && x >= w.x && x < w.x + w.w) { x = w.x + w.w - 1; continue; }
            int dx = x < s.x ? s.x - x : x >= s.x + s.w ? x - (s.x + s.w - 1) : 0;
            u32 a = shadow_a[dy][dx] * alpha >> 8, *p = out + y * out_w + x;
            if (a) *p = mix(*p, 0, a);
        }
    }
}

void gfx_layer(const u32 *px, int w, int h, rect to, int r, u32 alpha)
{
    if (to.w < 1 || to.h < 1) return;
    rect d = rect_and(clip, to);
    int step_x = (w << 16) / to.w, step_y = (h << 16) / to.h;
    r = iclamp(r, 0, imin(MAX_R, imin(to.w, to.h) / 2));
    for (int y = d.y; y < d.y + d.h; y++) {
        int v = imax(0, (y - to.y) * step_y + (step_y - 65536) / 2), top = v >> 16, fy = v >> 8 & 255;
        const u32 *a = px + top * w, *b = top + 1 < h ? a + w : a;
        int edge_y = imin(y - to.y, to.y + to.h - 1 - y);
        u32 *p = out + y * out_w + d.x;
        for (int x = d.x; x < d.x + d.w; x++, p++) {
            int u = imax(0, (x - to.x) * step_x + (step_x - 65536) / 2), i = u >> 16, k = i + 1 < w ? i + 1 : i, fx = u >> 8 & 255;
            u32 c = fx | fy ? mix(mix(a[i], a[k], fx), mix(b[i], b[k], fx), fy) : a[i], show = alpha;
            int edge_x = imin(x - to.x, to.x + to.w - 1 - x);
            if (edge_y < r && edge_x < r) show = up256(round_cov[r][edge_y][edge_x]) * alpha >> 8;
            *p = show >= 256 ? c : mix(*p, c, show);
        }
    }
}

rect gfx_shadow_area(rect r) { return (rect){ r.x - SHADOW, r.y - SHADOW, r.w + 2 * SHADOW, r.h + 2 * SHADOW + 7 }; }

static void corners(rect r, bool save, u32 border)
{
    for (int c = 0; c < 4; c++)
        for (int j = 0; j < CORNER; j++)
            for (int i = 0; i < CORNER; i++) {
                int x = c & 1 ? r.x + r.w - 1 - i : r.x + i, y = c & 2 ? r.y + r.h - 1 - j : r.y + j;
                if (x < clip.x || y < clip.y || x >= clip.x + clip.w || y >= clip.y + clip.h) continue;
                u32 *p = out + y * out_w + x, *kept = &corner_px[c][j * CORNER + i];
                if (save) { *kept = *p; continue; }
                u32 inside = i && j ? round_cov[CORNER - 1][j - 1][i - 1] : 0;   // 테두리 안쪽
                *p = mix(*kept, mix(border, *p, up256(inside)), up256(round_cov[CORNER][j][i]));
            }
}
void gfx_corners_save(rect r) { corners(r, true, 0); }
void gfx_corners_round(rect r, u32 border) { corners(r, false, border); }

// ---------------------------------------------------------------- 배경화면

void gfx_wallpaper_make(u32 accent)
{
    static const struct { int r, a; } rings[] = { { 50, 40 }, { 35, 90 }, { 20, 256 } };   // 반지름은 높이의 비율
    int badge = 58, gap = 24, left = (gfx_w - TITLE_W - gap - badge) / 2, mid = gfx_h * 42 / 100;
    for (int y = 0; y < gfx_h; y++)
        for (int x = 0; x < gfx_w; x++) {
            u32 c = 0x111111;
            int dx = gfx_w - x, dy = gfx_h - y, d2 = dx * dx + dy * dy;
            for (int k = 0; k < COUNT(rings); k++) {
                int r = gfx_h * rings[k].r / 72;
                if (d2 >= (r + 1) * (r + 1)) continue;
                u32 a = 256;
                if (d2 > (r - 1) * (r - 1)) a = iclamp(r * 16 + 8 - isqrt(d2 * 256), 0, 16) * 16;
                c = mix(c, accent, rings[k].a * a >> 8);
            }
            paper[y * gfx_w + x] = c;
        }
    gfx_target(paper, (rect){ 0, 0, gfx_w, gfx_h });
    draw_bits(left, mid - TITLE_H / 2, TITLE_W, TITLE_H, glyph_bits + TITLE_OFF, 4, 0xFFFFFF);
    left += TITLE_W + gap;                           // 로고 옆의 네모 S
    gfx_round(left, mid - badge / 2, badge, badge, 14, 0xFFFFFF, 256);
    draw_bits(left + (badge - BADGE_W) / 2, mid - BADGE_H / 2, BADGE_W, BADGE_H, glyph_bits + BADGE_OFF, 4, 0x111111);
    gfx_target(NULL, clip);
}

void gfx_wallpaper(rect r)
{
    r = rect_and(clip, r);
    for (int y = r.y; y < r.y + r.h; y++) memcpy(out + y * out_w + r.x, paper + y * gfx_w + r.x, r.w * 4);
}

// ---------------------------------------------------------------- 화면으로 보내기

static int cur_shape = CURSOR_NONE, cur_x, cur_y;
static const struct { int icon, hx, hy; } cursors[] = {
    { 0, 0, 0 }, { ICON_CUR_ARROW, 3, 2 }, { ICON_CUR_TEXT, 12, 12 },
    { ICON_CUR_WE, 12, 12 }, { ICON_CUR_NS, 12, 12 }, { ICON_CUR_NWSE, 12, 12 },
};

static rect cursor_rect(void)
{
    if (!cur_shape) return (rect){ 0, 0, 0, 0 };
    return (rect){ cur_x - cursors[cur_shape].hx, cur_y - cursors[cur_shape].hy, 24, 24 };
}

void gfx_present(int x, int y, int w, int h)
{
    static u32 line[LINE_MAX];
    rect r = rect_and((rect){ x, y, w, h }, (rect){ 0, 0, gfx_w, gfx_h });
    rect c = cursor_rect(), over = rect_and(r, c);
    const u32 *px = cur_shape ? find_icon(cursors[cur_shape].icon, 24) : NULL;

    for (int j = r.y; j < r.y + r.h; j++) {
        const u32 *src = back + j * gfx_w + r.x;
        if (over.w && j >= over.y && j < over.y + over.h) {   // 커서는 화면으로 나갈 때만 겹침
            memcpy(line, src, r.w * 4);
            for (int i = over.x; i < over.x + over.w; i++) {
                u32 p = px[(j - c.y) * 24 + i - c.x];
                line[i - r.x] = mix(line[i - r.x], p & 0xFFFFFF, up256(p >> 24));
            }
            src = line;
        }
        screen_put(r.x, j, src, r.w);
    }
}

static void cursor_change(int shape, int x, int y)
{
    rect old = cursor_rect();
    cur_shape = shape;
    cur_x = x;
    cur_y = y;
    rect now = cursor_rect(), both = rect_or(old, now);
    if (both.w * both.h <= 4096) { gfx_present(both.x, both.y, both.w, both.h); return; }
    gfx_present(old.x, old.y, old.w, old.h);
    gfx_present(now.x, now.y, now.w, now.h);
}
void gfx_cursor(int shape) { if (shape != cur_shape) cursor_change(shape, cur_x, cur_y); }
void gfx_cursor_move(int x, int y) { if (x != cur_x || y != cur_y) cursor_change(cur_shape, x, y); }
