// 지뢰찾기
#include "../kernel/wm.h"

enum { CELL_MAX = 30, HEAD = 90, PAD = 12, MAX = 16 };
enum { OPEN = 1, FLAG = 2, MINE = 4 };
enum { READY, PLAYING, WON, LOST };

struct mines {
    u8 cell[MAX][MAX], near[MAX][MAX];
    int size, cell_px, mines, flags, opened, state, hit_x, hit_y;
    int hover_x, hover_y;
    u32 start, seconds;
    bool flag_mode;
};

static bool in(const struct mines *m, int x, int y) { return x >= 0 && y >= 0 && x < m->size && y < m->size; }

static void reset(struct window *w, int size)
{
    struct mines *m = w->state;
    bool flag_mode = m->flag_mode;
    memset(m, 0, sizeof *m);
    m->flag_mode = flag_mode;
    m->size = size;
    m->cell_px = imin(CELL_MAX, (gfx_h - TASKBAR - TITLE_BAR - 1 - HEAD - PAD) / size);
    m->mines = size == 9 ? 10 : 40;
    m->hover_x = m->hover_y = -1;
    wm_redraw(w);
}

static void lay(struct mines *m, int sx, int sy)     // 처음 누른 칸과 그 둘레에는 지뢰를 두지 않음
{
    for (int left = m->mines; left;) {
        int x = random() % m->size, y = random() % m->size;
        if (m->cell[y][x] & MINE || (x >= sx - 1 && x <= sx + 1 && y >= sy - 1 && y <= sy + 1)) continue;
        m->cell[y][x] |= MINE;
        left--;
        for (int j = y - 1; j <= y + 1; j++)
            for (int i = x - 1; i <= x + 1; i++) if (in(m, i, j)) m->near[j][i]++;
    }
    m->state = PLAYING;
    m->start = ticks_ms;
}

static void finish(struct mines *m, int state)
{
    m->state = state;
    m->seconds = (ticks_ms - m->start) / 1000;
    if (state != WON) return;
    m->flags = m->mines;
    for (int y = 0; y < m->size; y++)
        for (int x = 0; x < m->size; x++) if (m->cell[y][x] & MINE) m->cell[y][x] |= FLAG;
}

static void open_cell(struct mines *m, int x, int y)
{
    static u8 stack[MAX * MAX][2];
    int n = 0;
    if (m->cell[y][x] & (OPEN | FLAG)) return;
    if (m->cell[y][x] & MINE) { m->hit_x = x; m->hit_y = y; finish(m, LOST); return; }
    m->cell[y][x] |= OPEN;
    stack[n][0] = x, stack[n++][1] = y;
    while (n) {
        n--;
        x = stack[n][0], y = stack[n][1];
        m->opened++;
        if (m->near[y][x]) continue;
        for (int j = y - 1; j <= y + 1; j++)
            for (int i = x - 1; i <= x + 1; i++)
                if (in(m, i, j) && !(m->cell[j][i] & (OPEN | FLAG | MINE)))
                    m->cell[j][i] |= OPEN, stack[n][0] = i, stack[n++][1] = j;
    }
    if (m->opened == m->size * m->size - m->mines) finish(m, WON);
}

static void open_around(struct mines *m, int x, int y)   // 숫자만큼 깃발을 꽂았으면 나머지를 한꺼번에
{
    int flags = 0;
    for (int j = y - 1; j <= y + 1; j++)
        for (int i = x - 1; i <= x + 1; i++) flags += in(m, i, j) && m->cell[j][i] & FLAG;
    if (flags != m->near[y][x]) return;
    for (int j = y - 1; j <= y + 1; j++)
        for (int i = x - 1; i <= x + 1; i++)
            if (in(m, i, j) && m->state == PLAYING) open_cell(m, i, j);
}

static int buttons(struct window *w, struct button *b)
{
    struct mines *m = w->state;
    b[0] = (struct button){ { PAD, 10, 54, 30 }, "초급", m->size == 9 ? BTN_ON : BTN_NORMAL };
    b[1] = (struct button){ { PAD + 60, 10, 54, 30 }, "중급", m->size == 16 ? BTN_ON : BTN_NORMAL };
    b[2] = (struct button){ { w->w - PAD - 74, 10, 74, 30 }, "새 게임", BTN_ACCENT };
    b[3] = (struct button){ { w->w - PAD - 74, 48, 74, 30 }, "깃발", m->flag_mode ? BTN_ON : BTN_NORMAL };
    return 4;
}

static u32 seconds(const struct mines *m)
{
    return m->state == PLAYING ? (ticks_ms - m->start) / 1000 : m->seconds;
}

static void draw(struct window *w)
{
    static const u32 ink[] = { 0, 0x2E6BE6, 0x178A5A, 0xD9301A, 0x6A3FD0, 0xA0521A, 0x12858F, 0x111111, 0x6B6B66 };
    struct mines *m = w->state;
    struct button b[4];
    int cell = m->cell_px, in_cell = (cell - 20) / 2;
    char s[64];
    gfx_fill(0, 0, w->w, w->h, PANEL);
    ui_buttons(w, b, buttons(w, b));
    if (m->state == WON) fmt(s, sizeof s, "성공! %d초 걸렸습니다", (int)m->seconds);
    else if (m->state == LOST) fmt(s, sizeof s, "지뢰를 밟았습니다");
    else fmt(s, sizeof s, "지뢰 %d   %d초", m->mines - m->flags, (int)seconds(m));
    gfx_text(PAD + 2, 53, s, FONT_BOLD, m->state == LOST ? 0xC2281A : m->state == WON ? 0x178A5A : INK);

    for (int y = 0; y < m->size; y++)
        for (int x = 0; x < m->size; x++) {
            int px = PAD + x * cell, py = HEAD + y * cell, c = m->cell[y][x];
            bool show_mine = m->state == LOST && c & MINE && !(c & FLAG);
            bool hot = x == m->hover_x && y == m->hover_y && m->state <= PLAYING;
            if (c & OPEN || show_mine)
                gfx_round(px + 1, py + 1, cell - 2, cell - 2, 4, show_mine && x == m->hit_x && y == m->hit_y ? 0xFF9C8C : WHITE, 256);
            else gfx_round(px + 1, py + 1, cell - 2, cell - 2, 4, hot ? 0xC4C4BE : 0xD3D3CD, 256);
            if (show_mine) gfx_icon(px + in_cell, py + in_cell, ICON_SYM_MINE, 20);
            else if (c & FLAG) {
                gfx_icon(px + in_cell, py + in_cell, ICON_SYM_FLAG, 20);
                if (m->state == LOST && !(c & MINE)) gfx_stroke((px + 6) * 16, (py + 6) * 16, (px + cell - 6) * 16, (py + cell - 6) * 16, 30, 0x111111);
            } else if (c & OPEN && m->near[y][x]) {
                char d[2] = { '0' + m->near[y][x], 0 };
                gfx_text_center(px, py, cell, cell, d, FONT_BOLD, ink[m->near[y][x]]);
            }
        }
}

static void event(struct window *w, const struct event *e)
{
    struct mines *m = w->state;
    struct button b[4];
    int cell = m->cell_px;
    int hit = ui_buttons_event(w, b, buttons(w, b), e);
    if (hit == 0 || hit == 1) {
        int size = hit ? 16 : 9;
        reset(w, size);
        wm_resize(w, size * m->cell_px + 2 * PAD, size * m->cell_px + HEAD + PAD);
    }
    if (hit == 2) reset(w, m->size);
    if (hit == 3) m->flag_mode = !m->flag_mode, wm_redraw(w);
    if (e->type == EV_TICK && m->state == PLAYING && seconds(m) != m->seconds) {
        m->seconds = seconds(m);
        wm_redraw_part(w, 0, 46, w->w, 36);
    }

    int x = e->x >= PAD ? (e->x - PAD) / cell : -1, y = e->y >= HEAD ? (e->y - HEAD) / cell : -1;
    if (e->type == EV_MOVE || e->type == EV_LEAVE) {
        if (e->type == EV_LEAVE || !in(m, x, y)) x = y = -1;
        if (x == m->hover_x && y == m->hover_y) return;
        if (m->hover_x >= 0) wm_redraw_part(w, PAD + m->hover_x * cell, HEAD + m->hover_y * cell, cell, cell);
        m->hover_x = x, m->hover_y = y;
        if (x >= 0) wm_redraw_part(w, PAD + x * cell, HEAD + y * cell, cell, cell);
    }
    if (e->type != EV_DOWN || !in(m, x, y) || m->state > PLAYING) return;
    bool flag = e->button == BTN_RIGHT || (m->flag_mode && !(m->cell[y][x] & OPEN));
    if (flag) {
        if (m->cell[y][x] & OPEN) return;
        m->cell[y][x] ^= FLAG;
        m->flags += m->cell[y][x] & FLAG ? 1 : -1;
    } else {
        if (m->state == READY && !(m->cell[y][x] & FLAG)) lay(m, x, y);
        if (m->cell[y][x] & OPEN) open_around(m, x, y);
        else if (m->state == PLAYING) open_cell(m, x, y);
    }
    wm_redraw(w);
}

static bool open(struct window *w, const char *arg) { reset(w, 9); return true; }

const struct app app_mines = {
    .name = "지뢰찾기", .id = "mines", .icon = ICON_MINES,
    .w = 9 * CELL_MAX + 2 * PAD, .h = 9 * CELL_MAX + HEAD + PAD, .state_size = sizeof(struct mines),
    .open = open, .draw = draw, .event = event,
};
