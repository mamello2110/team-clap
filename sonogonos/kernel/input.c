// 입력: PS/2 키보드와 마우스, 그리고 QEMU/VMware/v86의 절대 좌표 마우스
//
// 인터럽트에서는 바이트만 쌓아 두고, 해석은 메인 루프의 input_next()에서 합니다.
#include "sys.h"

int mouse_x, mouse_y;
static int buttons, screen_w, screen_h;

static volatile u16 raw[256];                        // 0x100 비트 = 마우스 바이트
static volatile u8 raw_in, raw_out;
static struct input queue[128];
static u32 q_in, q_out;

static int mods;
static bool caps, caps_down, hangul_down, numlock = true;
static u8 prefix;                                    // 0xE0 / 0xE1
static int skip;

static u8 packet[4];
static int packet_len, packet_size = 3;
static bool vm_mouse, vm_seen;
static u32 vm_polled;

// ---------------------------------------------------------------- PS/2

static void ps2_wait(void) { for (int i = 0; i < 100000 && (inb(0x64) & 2); i++) { } }
static void ps2_cmd(u8 c) { ps2_wait(); outb(0x64, c); }
static void ps2_data(u8 v) { ps2_wait(); outb(0x60, v); }

static int ps2_read(void)
{
    for (int i = 0; i < 100000; i++)
        if (inb(0x64) & 1) return inb(0x60);
    return -1;
}

static int mouse_cmd(u8 c) { ps2_cmd(0xD4); ps2_data(c); return ps2_read(); }

struct vm { u32 a, b, c, d; };
static struct vm vm_call(u32 cmd, u32 arg)
{
    struct vm r = { 0x564D5868, arg, cmd, 0x5658 };
    asm volatile("inl %%dx, %%eax" : "+a"(r.a), "+b"(r.b), "+c"(r.c), "+d"(r.d));
    return r;
}

static void vm_mouse_init(void)
{
    vm_mouse = false;
    struct vm r = vm_call(10, 0);
    if (r.a == 0xFFFFFFFF || r.b != 0x564D5868) return;
    vm_call(41, 0x45414552);                         // 켜기
    if (!(vm_call(40, 0).a & 0xFFFF)) return;
    if (vm_call(39, 1).a != 0x3442554A) return;
    vm_call(41, 0x53424152);                         // 절대 좌표 요청
    vm_mouse = true;
}

void input_init(int w, int h)
{
    screen_w = w;
    screen_h = h;
    mouse_x = w / 2;
    mouse_y = h / 2;

    ps2_cmd(0xAD);
    ps2_cmd(0xA7);
    for (int i = 0; i < 64 && (inb(0x64) & 1); i++) inb(0x60);
    ps2_cmd(0x20);
    int cfg = ps2_read();
    ps2_cmd(0x60);
    ps2_data(((cfg < 0 ? 0 : cfg) | 0x43) & ~0x30);  // IRQ1, IRQ12, 스캔코드 변환
    ps2_cmd(0xAE);
    ps2_data(0xF4);
    ps2_read();

    ps2_cmd(0xA8);
    mouse_cmd(0xF6);
    static const u8 rates[] = { 200, 100, 80 };      // 이 순서로 보내면 휠이 켜짐
    for (int i = 0; i < 3; i++) mouse_cmd(0xF3), mouse_cmd(rates[i]);
    mouse_cmd(0xF2);
    if (ps2_read() == 3) packet_size = 4;
    mouse_cmd(0xF3), mouse_cmd(100);
    mouse_cmd(0xF4);
    vm_mouse_init();
}

void input_irq(void)
{
    for (int i = 0; i < 16; i++) {
        u8 st = inb(0x64);
        if (!(st & 1)) break;
        u16 v = inb(0x60) | (st & 0x20 ? 0x100 : 0);
        if ((u8)(raw_in + 1) != raw_out) raw[raw_in] = v, raw_in++;
    }
}

// ---------------------------------------------------------------- 해석

static void push(struct input e)
{
    struct input *last = &queue[(q_in - 1) % COUNT(queue)];
    if (e.type == IN_MOVE && q_in != q_out && last->type == IN_MOVE) { *last = e; return; }
    if (q_in - q_out >= COUNT(queue)) return;
    queue[q_in++ % COUNT(queue)] = e;
}

static void mouse_apply(int x, int y, int now, int wheel)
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

static void vm_poll(void)
{
    for (int i = 0; i < 256; i++) {
        u32 st = vm_call(40, 0).a;
        if (st >> 16 == 0xFFFF) { vm_mouse_init(); return; }
        if ((st & 0xFFFF) < 4) return;
        struct vm r = vm_call(39, 4);
        int b = (r.a & 0x20 ? BTN_LEFT : 0) | (r.a & 0x10 ? BTN_RIGHT : 0) | (r.a & 0x08 ? BTN_MIDDLE : 0);
        vm_seen = true;
        if (r.a & 0x10000) mouse_apply(mouse_x + (i32)r.b, mouse_y - (i32)r.c, b, (int8_t)r.d);
        else mouse_apply((r.b & 0xFFFF) * (screen_w - 1) / 0xFFFF, (r.c & 0xFFFF) * (screen_h - 1) / 0xFFFF,
                         b, (int8_t)r.d);
    }
}

static void mouse_byte(u8 v)
{
    if (packet_len == 0 && !(v & 0x08)) return;      // 첫 바이트가 아니면 다시 맞춤
    packet[packet_len++] = v;
    if (packet_len < packet_size) return;
    packet_len = 0;
    if (vm_mouse) {                                  // 절대 좌표가 오면 그쪽만 믿음
        vm_poll();
        if (vm_seen) return;
    }
    int dx = packet[1] - (packet[0] << 4 & 0x100), dy = packet[2] - (packet[0] << 3 & 0x100);
    if (packet[0] & 0xC0) dx = dy = 0;
    int wheel = packet_size == 4 ? (int8_t)(packet[3] << 4) >> 4 : 0;
    mouse_apply(mouse_x + dx, mouse_y - dy, packet[0] & 7, wheel);
}

static void key_event(int key, int base)
{
    push((struct input){ .type = IN_KEY, .key = key, .base = base, .mods = mods, .x = mouse_x, .y = mouse_y });
}

static void key_byte(u8 v)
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

bool input_pending(void) { return raw_in != raw_out || q_in != q_out; }

bool input_next(struct input *out)
{
    while (raw_in != raw_out) {
        u16 v = raw[raw_out];
        raw_out++;
        if (v & 0x100) mouse_byte(v);
        else key_byte(v);
    }
    if (vm_mouse && ticks_ms - vm_polled >= 8) {
        vm_polled = ticks_ms;
        vm_poll();
    }
    if (q_in == q_out) return false;
    *out = queue[q_out++ % COUNT(queue)];
    return true;
}
