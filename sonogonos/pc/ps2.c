// PS/2 키보드와 마우스, 그리고 QEMU/VMware의 절대 좌표 마우스
//
// 인터럽트에서는 바이트만 쌓아 두고, 해석은 메인 루프의 ps2_poll()에서 합니다.
#include "pc.h"
#include "../kernel/gfx.h"

static volatile u16 raw[256];                        // 0x100 비트 = 마우스 바이트
static volatile u8 raw_in, raw_out;

static u8 packet[4];
static int packet_len, packet_size = 3;
static bool vm_mouse, vm_seen;
static u32 vm_polled;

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
    if (!cpu_virtual()) return;
    struct vm r = vm_call(10, 0);
    if (r.a == 0xFFFFFFFF || r.b != 0x564D5868) return;
    vm_call(41, 0x45414552);                         // 켜기
    if (!(vm_call(40, 0).a & 0xFFFF)) return;
    if (vm_call(39, 1).a != 0x3442554A) return;
    vm_call(41, 0x53424152);                         // 절대 좌표 요청
    vm_mouse = true;
}

bool ps2_mouse_init(void)
{
    ps2_cmd(0xA8);
    if (mouse_cmd(0xF6) < 0) return false;
    static const u8 rates[] = { 200, 100, 80 };      // 이 순서로 보내면 휠이 켜짐
    for (int i = 0; i < 3; i++) mouse_cmd(0xF3), mouse_cmd(rates[i]);
    mouse_cmd(0xF2);
    if (ps2_read() == 3) packet_size = 4;
    mouse_cmd(0xF3), mouse_cmd(100);
    bool ok = mouse_cmd(0xF4) == 0xFA;
    vm_mouse_init();
    return ok;
}

void ps2_init(void)
{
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

    ps2_mouse_init();
}

void ps2_take(bool mouse_only)
{
    for (int i = 0; i < 16; i++) {
        u8 st = inb(0x64);
        if (!(st & 1) || (mouse_only && !(st & 0x20))) break;
        u16 v = inb(0x60) | (st & 0x20 ? 0x100 : 0);
        if ((u8)(raw_in + 1) != raw_out) raw[raw_in] = v, raw_in++;
    }
}

bool ps2_waiting(void) { return raw_in != raw_out; }

static void vm_poll(void)
{
    for (int i = 0; i < 256; i++) {
        u32 st = vm_call(40, 0).a;
        if (st >> 16 == 0xFFFF) { vm_mouse_init(); return; }
        if ((st & 0xFFFF) < 4) return;
        struct vm r = vm_call(39, 4);
        int b = (r.a & 0x20 ? BTN_LEFT : 0) | (r.a & 0x10 ? BTN_RIGHT : 0) | (r.a & 0x08 ? BTN_MIDDLE : 0);
        vm_seen = true;
        if (r.a & 0x10000) input_mouse(mouse_x + (i32)r.b, mouse_y - (i32)r.c, b, (int8_t)r.d);
        else input_mouse((r.b & 0xFFFF) * (gfx_w - 1) / 0xFFFF, (r.c & 0xFFFF) * (gfx_h - 1) / 0xFFFF,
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
    input_mouse(mouse_x + dx, mouse_y - dy, packet[0] & 7, wheel);
}

void ps2_poll(void)
{
    while (raw_in != raw_out) {
        u16 v = raw[raw_out];
        raw_out++;
        if (v & 0x100) mouse_byte(v);
        else input_key(v);
    }
    if (vm_mouse && ticks_ms - vm_polled >= 8) {     // 인터럽트 없이 쌓인 움직임도 놓치지 않게
        vm_polled = ticks_ms;
        vm_poll();
    }
}
