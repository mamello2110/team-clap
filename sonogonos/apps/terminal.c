// 터미널
#include "../kernel/fs.h"
#include "../kernel/wm.h"

enum { LINES = 300, COLS = 160, PAD = 12, INPUT_MAX = 200, HISTORY = 16 };
enum { C_TEXT, C_DIM, C_ACCENT, C_ERROR };
static const char prompt[] = "sonogon> ";

struct term {
    u16 text[LINES][COLS];                           // 한글은 두 칸을 쓰고 뒤 칸은 0xFFFF
    u8 color[LINES][COLS];
    int row, col;                                    // row는 계속 커지고 LINES로 나눈 나머지를 씀
    int scroll;                                      // 위로 올려 본 줄 수
    u16 input[INPUT_MAX];
    int len, cur;
    u16 history[HISTORY][INPUT_MAX];
    int history_len[HISTORY], histories, history_at;
    bool caret;
    u32 caret_ms;
};

static int cols(const struct window *w) { return iclamp((w->w - 2 * PAD) / 8, 20, COLS); }
static int rows(const struct window *w) { return imax(1, (w->h - 2 * PAD) / LINE_MONO); }
static int cells(u32 c) { return gfx_char_w(c, FONT_MONO) / 8; }

static void newline(struct term *t)
{
    t->row++;
    t->col = 0;
    memset(t->text[t->row % LINES], 0, sizeof t->text[0]);
}

static void put(struct window *w, u32 c, int color)
{
    struct term *t = w->state;
    if (c == '\n') { newline(t); return; }
    int n = cells(c);
    if (t->col + n > cols(w)) newline(t);
    u16 *line = t->text[t->row % LINES];
    line[t->col] = c;
    t->color[t->row % LINES][t->col] = color;
    if (n == 2) line[t->col + 1] = 0xFFFF;
    t->col += n;
}

static void print(struct window *w, const char *s, int color)
{
    for (u32 c; (c = utf8_next(&s));) put(w, c, color);
}

__attribute__((format(printf, 2, 3)))
static void printf_(struct window *w, const char *f, ...)
{
    char s[256];
    va_list ap;
    va_start(ap, f);
    vfmt(s, sizeof s, f, ap);
    va_end(ap);
    print(w, s, C_TEXT);
}

// ---------------------------------------------------------------- 명령

struct command { const char *name, *usage, *help; void (*run)(struct window *, char *arg); };
extern const struct command commands[];
extern const int command_count;

static void c_help(struct window *w, char *arg)
{
    for (int i = 0; i < command_count; i++) {
        print(w, "  ", C_TEXT);
        int start = ((struct term *)w->state)->col;
        print(w, commands[i].name, C_ACCENT);
        print(w, " ", C_TEXT);
        print(w, commands[i].usage, C_DIM);
        while (((struct term *)w->state)->col < start + 22) put(w, ' ', C_TEXT);
        printf_(w, "%s\n", commands[i].help);
    }
}

static void c_clear(struct window *w, char *arg)
{
    struct term *t = w->state;
    memset(t->text, 0, sizeof t->text);
    t->row = t->col = 0;
}

static void c_echo(struct window *w, char *arg) { print(w, arg, C_TEXT); print(w, "\n", C_TEXT); }

static void c_ls(struct window *w, char *arg)
{
    char s[24];
    serial_write("ls:\n");                           // tests/smoke.py가 읽음
    for (int i = 0; i < fs_count; i++) {
        serial_write("  ");
        serial_write(fs_files[i]->name);
        serial_write("\n");
        print(w, "  ", C_TEXT);
        print(w, fs_files[i]->name, C_TEXT);
        do put(w, ' ', C_TEXT); while (((struct term *)w->state)->col < 34);
        print(w, ui_size(s, sizeof s, fs_files[i]->size), C_DIM);
        print(w, "\n", C_TEXT);
    }
    if (!fs_count) print(w, "파일이 없습니다.\n", C_DIM);
}

static struct file *need_file(struct window *w, const char *name)
{
    struct file *f = fs_find(name);
    if (!*name) print(w, "파일 이름을 적어 주세요. 예: cat 할 일.txt\n", C_ERROR);
    else if (!f) print(w, "그런 파일이 없습니다. ls로 목록을 볼 수 있습니다.\n", C_ERROR);
    return f;
}

static void c_cat(struct window *w, char *arg)
{
    struct file *f = need_file(w, arg);
    if (!f) return;
    if (str_ends(arg, ".pic")) { print(w, "그림 파일입니다. open으로 열어 보세요.\n", C_ERROR); return; }
    const char *s = (const char *)f->data, *end = s + f->size;
    while (s < end) {
        u32 c = utf8_next(&s);
        if (!c) break;
        if (c != '\r') put(w, c, C_TEXT);
    }
    if (((struct term *)w->state)->col) print(w, "\n", C_TEXT);
}

static void c_write(struct window *w, char *arg)
{
    char *text = arg;
    while (*text && *text != ' ') text++;
    if (*text) *text++ = 0;
    if (!*arg) { print(w, "예: write 메모.txt 우유 사기\n", C_ERROR); return; }
    int n = strlen(text);
    text[n] = '\n';
    if (fs_write(arg, text, n + 1)) printf_(w, "%s 저장했습니다.\n", arg);
    else print(w, "저장할 공간이 없습니다.\n", C_ERROR);
}

static void c_rm(struct window *w, char *arg)
{
    if (!need_file(w, arg)) return;
    fs_delete(arg);
    printf_(w, "%s 삭제했습니다.\n", arg);
}

static void c_open(struct window *w, char *arg)
{
    for (int i = 0; i < app_count; i++)
        if (!strcmp(arg, app_list[i]->id) || !strcmp(arg, app_list[i]->name)) { wm_open(app_list[i], ""); return; }
    if (wm_open_file(arg)) return;
    print(w, "열 수 있는 앱:", C_TEXT);
    for (int i = 0; i < app_count; i++) printf_(w, " %s", app_list[i]->id);
    print(w, "\n파일 이름을 적어도 됩니다.\n", C_TEXT);
}

static void c_date(struct window *w, char *arg)
{
    struct datetime t;
    time_now(&t);
    printf_(w, "%d년 %d월 %d일 %02d:%02d:%02d\n", t.year, t.mon, t.day, t.hour, t.min, t.sec);
}

static void c_sys(struct window *w, char *arg)
{
    char cpu[52];
    cpu_name(cpu, sizeof cpu);
    u32 s = ticks_ms / 1000;
    print(w, "SonogonOS 1.0\n", C_ACCENT);
    printf_(w, "CPU     %s\n", cpu);
    printf_(w, "메모리  %dMB 중 %dMB 사용\n", (int)(mem_total_kb / 1024), (int)(mem_used_kb() / 1024));
    printf_(w, "화면    %d x %d\n", gfx_w, gfx_h);
    printf_(w, "켜진 지 %d분 %d초\n", (int)(s / 60), (int)(s % 60));
}

static void c_reboot(struct window *w, char *arg) { sys_reboot(); }
static void c_shutdown(struct window *w, char *arg) { sys_shutdown(); }
static void c_crash(struct window *w, char *arg) { asm volatile("ud2"); }

const struct command commands[] = {
    { "help", "", "명령 목록", c_help },
    { "ls", "", "파일 목록", c_ls },
    { "cat", "<파일>", "파일 내용 보기", c_cat },
    { "write", "<파일> <글>", "글을 파일로 저장", c_write },
    { "rm", "<파일>", "파일 삭제", c_rm },
    { "open", "<앱 또는 파일>", "앱이나 파일 열기", c_open },
    { "echo", "<글>", "글을 그대로 출력", c_echo },
    { "date", "", "날짜와 시간", c_date },
    { "sys", "", "시스템 정보", c_sys },
    { "clear", "", "화면 지우기", c_clear },
    { "reboot", "", "다시 시작", c_reboot },
    { "shutdown", "", "끄기", c_shutdown },
    { "crash", "", "일부러 오류를 내서 오류 화면 보기", c_crash },
};
const int command_count = COUNT(commands);

static void run(struct window *w)
{
    struct term *t = w->state;
    char line[INPUT_MAX * 3 + 2];
    utf8_from_u16(line, sizeof line - 1, t->input, t->len);
    for (int i = 0; i < t->len; i++) put(w, t->input[i], C_TEXT);
    put(w, '\n', C_TEXT);
    if (t->len) {
        int h = t->histories % HISTORY;
        memcpy(t->history[h], t->input, t->len * 2);
        t->history_len[h] = t->len;
        t->histories++;
    }
    t->history_at = t->histories;
    t->len = t->cur = 0;

    char *cmd = line, *end = line + strlen(line);
    while (*cmd == ' ') cmd++;
    while (end > cmd && end[-1] == ' ') *--end = 0;
    char *arg = cmd;
    while (*arg && *arg != ' ') arg++;
    if (*arg) *arg++ = 0;
    while (*arg == ' ') arg++;
    if (*cmd) {
        int i = 0;
        while (i < command_count && strcmp(commands[i].name, cmd)) i++;
        if (i < command_count) commands[i].run(w, arg);
        else {
            print(w, cmd, C_ERROR);
            print(w, " 명령은 없습니다. help를 입력해 보세요.\n", C_ERROR);
        }
    }
    print(w, prompt, C_ACCENT);
}

// ---------------------------------------------------------------- 화면

// 입력 중인 글을 프롬프트 뒤에 이어서 배치합니다. preedit는 커서 자리에 끼워 넣습니다.
struct spot { int row, col; };
static struct spot place(struct window *w, int upto, bool draw, int first_row)
{
    struct term *t = w->state;
    struct spot p = { t->row, t->col }, caret = p;
    u32 pre = wm_focused(w) ? ime_preedit() : 0;
    for (int i = 0; i <= t->len; i++) {
        if (i == t->cur) {
            caret = p;
            if (pre) {
                if (p.col + 2 > cols(w)) p.row++, p.col = 0;
                int x = PAD + p.col * 8, y = PAD + (p.row - first_row) * LINE_MONO;
                if (draw) gfx_char(x, y, pre, FONT_MONO, WHITE), gfx_fill(x, y + LINE_MONO - 1, 16, 1, WHITE);
                p.col += 2;
                caret = p;
            }
        }
        if (i == t->len) break;
        int n = cells(t->input[i]);
        if (p.col + n > cols(w)) p.row++, p.col = 0;
        if (draw) gfx_char(PAD + p.col * 8, PAD + (p.row - first_row) * LINE_MONO, t->input[i], FONT_MONO, WHITE);
        p.col += n;
    }
    return upto ? p : caret;
}

static int first_row(struct window *w)
{
    struct term *t = w->state;
    int last = place(w, 1, false, 0).row, oldest = imax(0, t->row - LINES + 1);
    int most = imax(0, last - rows(w) + 1 - oldest);
    t->scroll = iclamp(t->scroll, 0, most);
    return imax(oldest, last - rows(w) + 1) - t->scroll;
}

static void draw(struct window *w)
{
    static const u32 dim[] = { 0xE4E4E0, 0x8F8F88, 0, 0xFF8A7A };
    struct term *t = w->state;
    int top = first_row(w);
    gfx_fill(0, 0, w->w, w->h, 0x161615);
    rect old = gfx_push_clip(0, PAD, w->w, rows(w) * LINE_MONO);
    for (int r = top; r <= t->row && r < top + rows(w); r++) {
        const u16 *line = t->text[r % LINES];
        for (int c = 0; c < COLS; c++) {
            if (line[c] <= ' ' || line[c] == 0xFFFF) continue;
            int k = t->color[r % LINES][c];
            gfx_char(PAD + c * 8, PAD + (r - top) * LINE_MONO, line[c], FONT_MONO, k == C_ACCENT ? theme.accent : dim[k]);
        }
    }
    place(w, 1, true, top);
    struct spot at = place(w, 0, false, top);
    int x = PAD + at.col * 8, y = PAD + (at.row - top) * LINE_MONO;
    if (!wm_focused(w)) gfx_frame(x, y + 1, 8, LINE_MONO - 2, 0x6B6B66);
    else if (t->caret) gfx_fill(x, y + 1, 2, LINE_MONO - 2, theme.accent);
    gfx_pop_clip(old);
}

static void recall(struct term *t, int to)
{
    if (to < imax(0, t->histories - HISTORY) || to > t->histories) return;
    t->history_at = to;
    t->len = 0;
    if (to < t->histories) {
        t->len = t->history_len[to % HISTORY];
        memcpy(t->input, t->history[to % HISTORY], t->len * 2);
    }
    t->cur = t->len;
}

static void event(struct window *w, const struct event *e)
{
    struct term *t = w->state;
    if (e->type == EV_TICK) {
        if (!wm_focused(w) || ticks_ms - t->caret_ms < 530) return;
        t->caret = !t->caret;
        t->caret_ms = ticks_ms;
        struct spot at = place(w, 0, false, 0);
        wm_redraw_part(w, PAD + at.col * 8, PAD + (at.row - first_row(w)) * LINE_MONO, 2, LINE_MONO);
        return;
    }
    if (e->type == EV_WHEEL) {
        t->scroll -= e->wheel * 3;
        wm_redraw(w);
        return;
    }
    if (e->type == EV_CHAR) {
        if (t->len == INPUT_MAX) return;
        memmove(t->input + t->cur + 1, t->input + t->cur, (t->len - t->cur) * 2);
        t->input[t->cur++] = e->ch;
        t->len++;
    } else if (e->type == EV_KEY) {
        switch (e->key) {
        case K_ENTER: run(w); break;
        case K_LEFT: t->cur = imax(0, t->cur - 1); break;
        case K_RIGHT: t->cur = imin(t->len, t->cur + 1); break;
        case K_HOME: t->cur = 0; break;
        case K_END: t->cur = t->len; break;
        case K_UP: recall(t, t->history_at - 1); break;
        case K_DOWN: recall(t, t->history_at + 1); break;
        case K_PGUP: t->scroll += rows(w) - 1; wm_redraw(w); return;
        case K_PGDN: t->scroll -= rows(w) - 1; wm_redraw(w); return;
        case K_BACK: case K_DEL:
            if (e->key == K_BACK && !t->cur) return;
            if (e->key == K_BACK) t->cur--;
            if (t->cur == t->len) return;
            memmove(t->input + t->cur, t->input + t->cur + 1, (t->len - t->cur - 1) * 2);
            t->len--;
            break;
        default: return;
        }
    } else if (e->type != EV_PREEDIT) return;
    t->scroll = 0;
    t->caret = true;
    t->caret_ms = ticks_ms;
    wm_redraw(w);
}

static bool open(struct window *w, const char *arg)
{
    print(w, "SonogonOS 1.0 터미널\n", C_TEXT);
    print(w, "help를 입력하면 쓸 수 있는 명령이 나옵니다.\n\n", C_DIM);
    print(w, prompt, C_ACCENT);
    return true;
}

const struct app app_terminal = {
    .name = "터미널", .id = "terminal", .icon = ICON_TERMINAL,
    .w = 600, .h = 384, .min_w = 330, .min_h = 140, .text_input = true, .state_size = sizeof(struct term),
    .open = open, .draw = draw, .event = event,
};
