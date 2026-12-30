// 입력 해석: 키보드 신호와 마우스 상태를 이벤트로 바꿔 줄을 세웁니다.
#include "sys.h"

int mouse_x, mouse_y;
static int buttons, screen_w, screen_h;
static struct input queue[128];
static u32 q_in, q_out;

static int mods;
static bool caps, caps_down, hangul_down, numlock = true;
static u8 prefix;                                    // 0xE0 / 0xE1
static int skip;

void input_screen(int w, int h)
{
    screen_w = w;
    screen_h = h;
    mouse_x = imin(mouse_x, w - 1);
    mouse_y = imin(mouse_y, h - 1);
}

static void push(struct input e)
{
    struct input *last = &queue[(q_in - 1) % COUNT(queue)];
    if (e.type == IN_MOVE && q_in != q_out && last->type == IN_MOVE) { *last = e; return; }
    if (q_in - q_out >= COUNT(queue)) return;
    queue[q_in++ % COUNT(queue)] = e;
}

void input_mouse(int x, int y, int now, int wheel)
{
    x = iclamp(x, 0, screen_w - 1);
    y = iclamp(y, 0, screen_h - 1);
    if (x != mouse_x || y != mouse_y) {
        mouse_x = x;
        mouse_y = y;
        push((struct input){ .type = IN_MOVE, .x = x, .y = y, .mods = mods });
    }
    for (int b = 1; b <= 4; b <<= 1)
        if ((now ^ buttons) & b)
            push((struct input){ .type = now & b ? IN_DOWN : IN_UP, .button = b, .x = x, .y = y, .mods = mods });
    buttons = now;
    if (wheel) push((struct input){ .type = IN_WHEEL, .wheel = wheel, .x = x, .y = y, .mods = mods });
}

static void key_event(int key, int base)
{
    push((struct input){ .type = IN_KEY, .key = key, .base = base, .mods = mods, .x = mouse_x, .y = mouse_y });
}

void input_key(u8 v)
{
    static const char plain[] = "\0\0331234567890-=\b\tqwertyuiop[]\n\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
    static const char shift[] = "\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\n\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
    static const char pad[] = "789-456+1230.";       // 0x47~0x53
    static const u16 nav[] = { K_HOME, K_UP, K_PGUP, 0, K_LEFT, 0, K_RIGHT, 0, K_END, K_DOWN, K_PGDN, 0, K_DEL };

    if (skip) { skip--; return; }
    if (v == 0xE0) { prefix = v; return; }
    if (v == 0xE1) { skip = 2; return; }             // Pause 키
    bool ext = prefix == 0xE0;
    prefix = 0;

    // 한/영 키: 0x72/0xF2 쌍으로 오거나 0xF2만 옴
    if (v == 0x72 || v == 0xF2) {
        if (v == 0xF2 && hangul_down) { hangul_down = false; return; }
        if (v == 0x72) {
            if (hangul_down) return;
            hangul_down = true;
        }
        key_event(K_HANGUL, 0);
        return;
    }

    bool up = v & 0x80;
    u8 c = v & 0x7F;
    int mod = c == 0x1D ? MOD_CTRL : c == 0x38 && !ext ? MOD_ALT : (c == 0x2A || c == 0x36) && !ext ? MOD_SHIFT : 0;
    if (mod) { mods = up ? mods & ~mod : mods | mod; return; }
    if (c == 0x3A) {
        if (!up && !caps_down) caps = !caps;
        caps_down = !up;
        return;
    }
    if (up) return;
    if (ext) {
        if (c == 0x38) key_event(K_HANGUL, 0);       // 오른쪽 Alt = 한/영
        else if (c == 0x1C) key_event(K_ENTER, 0);
        else if (c == 0x35) key_event('/', '/');
        else if (c == 0x5B || c == 0x5C) key_event(K_WIN, 0);
        else if (c >= 0x47 && c <= 0x53 && nav[c - 0x47]) key_event(nav[c - 0x47], 0);
        return;
    }
    if (c >= 0x3B && c <= 0x3E) { key_event(K_F1 + c - 0x3B, 0); return; }
    if (c == 0x45) { numlock = !numlock; return; }
    if (c >= 0x47 && c <= 0x53) {
        bool op = c == 0x4A || c == 0x4E;
        if (op || numlock) key_event(pad[c - 0x47], pad[c - 0x47]);
        else if (nav[c - 0x47]) key_event(nav[c - 0x47], 0);
        return;
    }
    if (c >= sizeof plain - 1 || !plain[c]) return;
    int base = plain[c];
    bool big = mods & MOD_SHIFT;
    if (base >= 'a' && base <= 'z' && caps) big = !big;
    if (base == ' ' && mods & MOD_SHIFT) key_event(K_HANGUL, 0);
    else key_event(big ? shift[c] : base, base);
}

void input_press(int key, int base, int m)
{
    mods = m;
    if (key == ' ' && m & MOD_SHIFT) key_event(K_HANGUL, 0);
    else if (key) key_event(key, base);
}

bool input_pending(void) { return q_in != q_out; }

bool input_next(struct input *out)
{
    input_poll();
    if (q_in == q_out) return false;
    *out = queue[q_out++ % COUNT(queue)];
    return true;
}
