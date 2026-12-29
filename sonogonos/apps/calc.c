// 계산기
#include "../kernel/wm.h"

#ifdef __wasm__
typedef double real;                                 // WebAssembly에는 80비트 실수가 없음
#else
typedef long double real;
#endif

enum { KEYS = 20, KW = 72, KH = 50, GAP = 6, SCREEN = 104 };
static const char *const labels[KEYS] = {
    "C", "←", "%", "÷",
    "7", "8", "9", "×",
    "4", "5", "6", "−",
    "1", "2", "3", "+",
    "±", "0", ".", "=",
};
static const char codes[KEYS + 1] = "C\b%/789*456-123+~0.=";

struct calc {
    char entry[20];                                  // 지금 치고 있는 숫자 (비어 있으면 value를 보여 줌)
    double value, last;                              // 지금까지의 결과, 마지막으로 더하거나 곱한 수
    char op, last_op;
    bool error;
    char trail[64];                                  // 위에 작게 보이는 식
};

static void with_commas(const char *in, char *out)
{
    int whole = 0, n = 0;
    if (*in == '-') out[n++] = *in++;
    while (in[whole] >= '0' && in[whole] <= '9') whole++;
    for (int i = 0; in[i]; i++) {
        if (i && i < whole && (whole - i) % 3 == 0) out[n++] = ',';
        out[n++] = in[i];
    }
    out[n] = 0;
}

static void number_text(double v, char *out)         // 유효 숫자 12자리
{
    char digits[16], s[40];
    int n = 0, e = 0;
    if (v < 0) s[n++] = '-', v = -v;
    if (v == 0) { strcopy(out, "0", 40); return; }
    real m = v;
    while (m >= 10) m /= 10, e++;
    while (m < 1) m *= 10, e--;
    u64 r = (long long)(m * (real)1e11 + (real)0.5);
    if (r >= 1000000000000ull) r = udiv64(r, 10, NULL), e++;
    for (int i = 11; i >= 0; i--) {
        u32 d;
        r = udiv64(r, 10, &d);
        digits[i] = '0' + d;
    }
    int len = 12;
    while (len > 1 && digits[len - 1] == '0') len--;
    if (e > 11 || e < -8) {
        s[n++] = digits[0];
        if (len > 1) s[n++] = '.';
        for (int i = 1; i < imin(len, 9); i++) s[n++] = digits[i];
        fmt(s + n, sizeof s - n, "e%s%d", e < 0 ? "-" : "+", e < 0 ? -e : e);
    } else {
        if (e < 0) s[n++] = '0';
        for (int i = 0; i <= e; i++) s[n++] = i < len ? digits[i] : '0';
        if (len > e + 1) {
            s[n++] = '.';
            for (int i = e + 1; i < 0; i++) s[n++] = '0';
            for (int i = imax(e + 1, 0); i < len; i++) s[n++] = digits[i];
        }
        s[n] = 0;
    }
    with_commas(s, out);
}

static double parse(const char *s)
{
    real v = 0, scale = 1;
    bool neg = *s == '-', dot = false;
    for (s += neg; *s; s++) {
        if (*s == '.') { dot = true; continue; }
        v = v * 10 + (*s - '0');
        if (dot) scale *= 10;
    }
    return neg ? -(v / scale) : v / scale;
}

static double shown(const struct calc *c) { return *c->entry ? parse(c->entry) : c->value; }
static const char *op_text(char op) { return op == '+' ? " + " : op == '-' ? " − " : op == '*' ? " × " : " ÷ "; }

static void apply(struct calc *c, char op, double b)
{
    if (op == '+') c->value += b;
    if (op == '-') c->value -= b;
    if (op == '*') c->value *= b;
    if (op == '/') {
        if (b == 0) { c->error = true; return; }
        c->value /= b;
    }
    if (c->value > 1e300 || c->value < -1e300) c->error = true;
}

static void press(struct calc *c, char k)
{
    char a[40], b[40];
    if (k == 'C' || c->error) {
        memset(c, 0, sizeof *c);
        if (k < '0' || k > '9') return;
    }
    if ((k >= '0' && k <= '9') || k == '.') {
        int n = strlen(c->entry), digits = 0;
        for (int i = 0; i < n; i++) digits += c->entry[i] >= '0';
        if (!n && !c->op) c->trail[0] = 0;
        if (k == '.') {
            for (int i = 0; i < n; i++) if (c->entry[i] == '.') return;
            if (!n) c->entry[n++] = '0';
        } else if (digits >= 12) return;
        else if (!strcmp(c->entry, "0")) n = 0;
        c->entry[n] = k;
        c->entry[n + 1] = 0;
    } else if (k == '\b') {
        int n = strlen(c->entry);
        if (n) c->entry[n - 1] = 0;
        if (!strcmp(c->entry, "-")) c->entry[0] = 0;
        if (n && !*c->entry) strcopy(c->entry, "0", 2);
    } else if (k == '~') {
        if (!*c->entry) { c->value = -c->value; return; }
        if (*c->entry == '-') memmove(c->entry, c->entry + 1, strlen(c->entry));
        else if (strcmp(c->entry, "0")) memmove(c->entry + 1, c->entry, strlen(c->entry) + 1), *c->entry = '-';
    } else if (k == '%') {
        double v = shown(c) / 100;
        if (c->op == '+' || c->op == '-') v *= c->value;
        c->entry[0] = 0;
        if (c->op) {                                 // 200 + 10% = 220
            number_text(c->value, a);
            number_text(v, b);
            char op = c->op;
            apply(c, op, v);
            fmt(c->trail, sizeof c->trail, "%s%s%s =", a, op_text(op), b);
            c->op = 0;
        } else c->value = v;
    } else if (k == '=') {
        char op = c->op ? c->op : c->last_op;
        if (!op) { c->value = shown(c); c->entry[0] = 0; return; }
        double right = c->op ? shown(c) : c->last;
        if (!c->op && *c->entry) c->value = parse(c->entry);
        number_text(c->value, a);
        number_text(right, b);
        fmt(c->trail, sizeof c->trail, "%s%s%s =", a, op_text(op), b);
        apply(c, op, right);
        c->last = right;
        c->last_op = op;
        c->op = 0;
        c->entry[0] = 0;
    } else {                                         // + - * /
        if (c->op && *c->entry) apply(c, c->op, parse(c->entry));
        else if (*c->entry) c->value = parse(c->entry);
        c->op = k;
        c->last_op = 0;
        c->entry[0] = 0;
        number_text(c->value, a);
        fmt(c->trail, sizeof c->trail, "%s%s", a, op_text(k));
    }
}

static void keys(struct button *b)
{
    for (int i = 0; i < KEYS; i++)
        b[i] = (struct button){ { 12 + i % 4 * (KW + GAP), SCREEN + i / 4 * (KH + GAP), KW, KH }, labels[i],
                                i == KEYS - 1 ? BTN_ACCENT : BTN_NORMAL };
}

static void draw(struct window *w)
{
    struct calc *c = w->state;
    struct button b[KEYS];
    char s[40];
    gfx_fill(0, 0, w->w, w->h, PANEL);
    gfx_text(w->w - 20 - gfx_text_w(c->trail, FONT_UI), 14, c->trail, FONT_UI, SUB);
    if (c->error) {
        const char *msg = "계산할 수 없습니다";
        gfx_text(w->w - 20 - gfx_text_w(msg, FONT_BOLD), 56, msg, FONT_BOLD, 0xC2281A);
    } else {
        if (*c->entry) with_commas(c->entry, s);
        else number_text(c->value, s);
        gfx_text(w->w - 18 - gfx_text_w(s, FONT_BIG), 44, s, FONT_BIG, INK);
    }
    keys(b);
    ui_buttons(w, b, KEYS);
}

static void event(struct window *w, const struct event *e)
{
    struct calc *c = w->state;
    struct button b[KEYS];
    keys(b);
    int hit = ui_buttons_event(w, b, KEYS, e);
    char k = hit >= 0 ? codes[hit] : 0;
    if (e->type == EV_CHAR) k = e->ch == 'c' ? 'C' : e->ch == 'x' ? '*' : e->ch;
    if (e->type == EV_KEY) k = e->key == K_ENTER ? '=' : e->key == K_ESC || e->key == K_DEL ? 'C' : e->key == K_BACK ? '\b' : 0;
    if (!k) return;
    int i = 0;
    while (i < KEYS && codes[i] != k) i++;
    if (i == KEYS) return;
    press(c, k);
    wm_redraw_part(w, 0, 0, w->w, SCREEN);
}

static bool open(struct window *w, const char *arg) { return true; }

const struct app app_calc = {
    .name = "계산기", .id = "calc", .icon = ICON_CALC,
    .w = 24 + 4 * KW + 3 * GAP, .h = SCREEN + 5 * (KH + GAP) + 6, .state_size = sizeof(struct calc),
    .open = open, .draw = draw, .event = event,
};
