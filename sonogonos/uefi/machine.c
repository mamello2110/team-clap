// UEFI PC에서 켜지는 부분 (EFI/BOOT/BOOTX64.EFI)
//
// 메인보드 펌웨어의 화면, 키보드, 마우스 기능을 끝까지 그대로 씁니다. (ExitBootServices를 부르지 않음)
// 그래서 USB 키보드와 마우스도 드라이버 없이 되고, 디스크에는 아무것도 쓰지 않습니다.
#include "../kernel/wm.h"
#include "../pc/pc.h"
#include "efi.h"

int _fltused = 1;                                    // 실수를 쓰는 코드가 있으면 링커가 찾는 이름
volatile u32 ticks_ms;

static struct system_table *sys;
static struct boot_services *bs;
static u64 tsc_start, tsc_per_ms;

// ---------------------------------------------------------------- 화면: 메모리에 모았다가 바뀐 부분만 한 번에 내보냄

static struct graphics *gop;
static u32 *pixels, *big;                            // big = 고해상도 화면용으로 확대한 줄들
static int zoom = 1, off_x, off_y;
static rect changed;

void screen_put(int x, int y, const u32 *px, int n)
{
    memcpy(pixels + y * gfx_w + x, px, n * 4);
    changed = rect_or(changed, (rect){ x, y, n, 1 });
}

static void screen_flush(void)
{
    rect r = changed;
    changed = (rect){ 0, 0, 0, 0 };
    if (!r.w) return;
    if (zoom == 1) {
        gop->blt(gop, pixels, BLT_TO_SCREEN, r.x, r.y, off_x + r.x, off_y + r.y, r.w, r.h, gfx_w * 4);
        return;
    }
    int wide = r.w * zoom;
    for (int y = 0; y < r.h; y++) {
        u32 *row = big + y * zoom * wide, *out = row;
        const u32 *in = pixels + (r.y + y) * gfx_w + r.x;
        for (int x = 0; x < r.w; x++) for (int i = 0; i < zoom; i++) *out++ = in[x];
        for (int i = 1; i < zoom; i++) memcpy(row + i * wide, row, wide * 4);
    }
    gop->blt(gop, big, BLT_TO_SCREEN, 0, 0, off_x + r.x * zoom, off_y + r.y * zoom, wide, r.h * zoom, wide * 4);
}

static bool screen_init(int *w, int *h)
{
    if (bs->protocol(sys->out_handle, &GRAPHICS, (void **)&gop) && bs->find(&GRAPHICS, NULL, (void **)&gop)) return false;
    struct mode_info *info = gop->mode->info;
    if (info->width < 800 || info->height < 600) {   // 너무 작을 때만 화면 모드를 바꿈
        u32 best = 0, best_mode = 0;
        for (u32 i = 0; i < gop->mode->max; i++) {
            struct mode_info *m;
            u64 size;
            if (gop->query(gop, i, &size, &m) || m->width > 1920 || m->height > 1200) continue;
            if (m->width * m->height > best) best = m->width * m->height, best_mode = i;
        }
        if (best) gop->set(gop, best_mode);
        info = gop->mode->info;
    }
    zoom = imax(1, imin(info->width / 1280, info->height / 720));   // 4K 같은 화면은 2~3배로 키움
    *w = imin(info->width / zoom, 2560);
    *h = imin(info->height / zoom, 1600);
    off_x = (info->width - *w * zoom) / 2;
    off_y = (info->height - *h * zoom) / 2;
    u32 black = 0;
    gop->blt(gop, &black, 0, 0, 0, 0, 0, info->width, info->height, 0);
    return true;
}

// ---------------------------------------------------------------- 시계와 전원

static u64 rdtsc(void) { u32 lo, hi; asm volatile("rdtsc" : "=a"(lo), "=d"(hi)); return (u64)hi << 32 | lo; }

void time_now(struct datetime *t)
{
    static struct efi_time e = { .year = 2026, .mon = 1, .day = 1 };
    struct efi_time fresh;
    if (!sys->runtime->get_time(&fresh, NULL) && fresh.mon >= 1 && fresh.mon <= 12) e = fresh;
    *t = (struct datetime){ e.year, e.mon, e.day, e.hour, e.min, e.sec, 0 };
    t->wday = weekday(t->year, t->mon, t->day);
}

void sys_reboot(void)
{
    sys->runtime->reset(RESET_COLD, 0, 0, NULL);
    for (;;) asm volatile("hlt");
}

void sys_shutdown(void)
{
    sys->runtime->reset(RESET_OFF, 0, 0, NULL);
    ui_full_message("이제 컴퓨터를 꺼도 됩니다", "전원 단추를 길게 눌러 끄세요.", "");
    screen_flush();
    for (;;) asm volatile("hlt");
}

// ---------------------------------------------------------------- 키보드

enum { R_SHIFT = 1, L_SHIFT = 2, R_CTRL = 4, L_CTRL = 8, R_ALT = 16, L_ALT = 32, LOGO = 64 | 128 };
enum { SCAN_F5 = 0x0F, SCAN_ESC = 0x17 };
static struct text_in_ex *keys_ex;
static bool arrows_move;                             // 방향키로 마우스 움직이기

static void keys_init(void)
{
    if (bs->protocol(sys->in_handle, &TEXT_IN_EX, (void **)&keys_ex)) { keys_ex = NULL; return; }
    struct key_data k = { 0 };
    keys_ex->read(keys_ex, &k);
    u8 toggle = (k.toggle & 0x80 ? k.toggle : 0) | 0xC0;   // 한/영, 윈도우 키만 눌러도 알려 달라고 요청
    keys_ex->set_state(keys_ex, &toggle);
}

static bool key_read(struct key_data *k)
{
    *k = (struct key_data){ 0 };
    if (keys_ex) return !keys_ex->read(keys_ex, k);
    return !sys->in->read(sys->in, &k->key);
}

static void arrow_move(int scan)
{
    static u32 last;
    static int speed;
    speed = ticks_ms - last < 200 ? imin(speed + 3, 48) : 5;   // 누르고 있으면 점점 빨라짐
    last = ticks_ms;
    int dx = scan == 3 ? speed : scan == 4 ? -speed : 0, dy = scan == 2 ? speed : scan == 1 ? -speed : 0;
    input_mouse(mouse_x + dx, mouse_y + dy, 0, 0);
}

static void key_take(const struct key_data *k)
{
    static const u16 scans[] = { 0, K_UP, K_DOWN, K_RIGHT, K_LEFT, K_HOME, K_END, 0, K_DEL, K_PGUP, K_PGDN, K_F1, K_F2, K_F3, K_F4 };
    static const char up[] = "~!@#$%^&*()_+{}|:\"<>?", down[] = "`1234567890-=[]\\;',./";
    static u32 lone_ms;
    static bool held;
    u32 s = k->shift >> 31 ? k->shift : 0;
    int mods = (s & (R_SHIFT | L_SHIFT) ? MOD_SHIFT : 0) | (s & (R_CTRL | L_CTRL) ? MOD_CTRL : 0) | (s & L_ALT ? MOD_ALT : 0);
    int scan = k->key.scan, c = k->key.ch;

    if (!scan && !c) {                               // Shift, Alt 같은 키만 눌림
        bool again = held && ticks_ms - lone_ms < 550;   // 누르고 있어서 반복된 것
        held = true;
        if (s & (R_ALT | LOGO)) {
            lone_ms = ticks_ms;
            input_press(again ? 0 : s & R_ALT ? K_HANGUL : K_WIN, 0, mods);
        } else input_press(0, 0, mods);
        return;
    }
    held = false;
    if (scan == SCAN_F5) {
        arrows_move = !arrows_move;
        wm_notice(arrows_move ? "방향키로 마우스를 움직입니다. Enter = 누르기, F5 = 끄기" : "방향키가 원래대로 돌아왔습니다.");
        return;
    }
    if (arrows_move && scan >= 1 && scan <= 4) { arrow_move(scan); return; }
    if (arrows_move && c == '\r') {
        input_mouse(mouse_x, mouse_y, mods & MOD_SHIFT ? BTN_RIGHT : BTN_LEFT, 0);
        input_mouse(mouse_x, mouse_y, 0, 0);
        return;
    }
    if (scan) {
        int key = scan == SCAN_ESC ? K_ESC : scan < COUNT(scans) ? scans[scan] : 0;
        input_press(key, 0, mods);
        return;
    }
    if (c == '\r' || c == '\n') { input_press(K_ENTER, 0, mods); return; }
    if (c == '\b' || c == '\t') { input_press(c, 0, mods); return; }
    if (c < 27) c += 'a' - 1, mods |= MOD_CTRL;      // Ctrl+A가 1로 오는 펌웨어
    if (c < 32 || c > 126) return;
    int base = c;
    if (c >= 'A' && c <= 'Z') base = c + 32;
    for (int i = 0; up[i]; i++) if (c == up[i]) base = down[i];
    if (!s && base != c) mods |= MOD_SHIFT;          // Shift 상태를 알려 주지 않는 펌웨어
    input_press(c, base, mods);
}

// ---------------------------------------------------------------- 마우스, 터치패드, 터치스크린

enum { POINTERS = 8 };
static struct { struct pointer *p; i32 rest_x, rest_y; int buttons; } mice[POINTERS];
static struct { struct touch *t; int buttons; } touches[POINTERS];
static int n_mice, n_touches;
static bool ps2;

static void pointers_init(void)
{
    handle *list;
    u64 n;
    if (!bs->handles(ALL_HANDLES, NULL, NULL, &n, &list)) {   // 빠른 부팅이 건너뛴 USB 장치도 준비시킴
        for (u64 i = 0; i < n; i++) bs->connect(list[i], NULL, NULL, true);
        bs->free(list);
    }
    if (!bs->handles(BY_PROTOCOL, &POINTER, NULL, &n, &list)) {
        for (u64 i = 0; i < n && n_mice < POINTERS; i++)      // in_handle은 실제 장치가 아니라 모두 합친 것
            if (list[i] != sys->in_handle && !bs->protocol(list[i], &POINTER, (void **)&mice[n_mice].p)) n_mice++;
        bs->free(list);
    }
    if (!bs->handles(BY_PROTOCOL, &TOUCH, NULL, &n, &list)) {
        void *also;
        for (u64 i = 0; i < n && n_touches < POINTERS; i++)
            if (list[i] != sys->in_handle && bs->protocol(list[i], &POINTER, &also)
                && !bs->protocol(list[i], &TOUCH, (void **)&touches[n_touches].t)) n_touches++;
        bs->free(list);
    }
    if (!n_mice && !n_touches) {                     // 펌웨어가 마우스를 모르면 PS/2 방식 터치패드라도 직접 찾음
        u64 tpl = bs->raise_tpl(TPL_HIGH);
        ps2 = inb(0x64) != 0xFF && ps2_mouse_init();
        bs->restore_tpl(tpl);
    }
    arrows_move = !n_mice && !n_touches && !ps2;
}

static int scaled(i32 moved, u64 per_mm, i32 *rest)  // 펌웨어마다 다른 단위를 픽셀로 (보통 1mm = 8칸 = 8픽셀)
{
    int unit = per_mm && per_mm < 1000000 ? (int)per_mm : 8;
    int v = iclamp(moved, -100000, 100000) * 8 + *rest;
    *rest = v % unit;
    return v / unit;
}

void input_poll(void)
{
    struct key_data k;
    for (int i = 0; i < 32 && key_read(&k); i++) key_take(&k);

    for (int i = 0; i < n_mice; i++) {
        struct pointer_state s;
        if (mice[i].p->state(mice[i].p, &s)) continue;
        mice[i].buttons = (s.left ? BTN_LEFT : 0) | (s.right ? BTN_RIGHT : 0);
        int all = 0;
        for (int j = 0; j < n_mice; j++) all |= mice[j].buttons;
        input_mouse(mouse_x + scaled(s.x, mice[i].p->mode->x, &mice[i].rest_x),
                    mouse_y + scaled(s.y, mice[i].p->mode->y, &mice[i].rest_y), all, iclamp(s.z, -4, 4));
    }
    for (int i = 0; i < n_touches; i++) {
        struct touch *t = touches[i].t;
        struct touch_state s;
        if (t->state(t, &s) || t->mode->max_x <= t->mode->min_x || t->mode->max_y <= t->mode->min_y) continue;
        input_mouse((s.x - t->mode->min_x) * (gfx_w - 1) / (t->mode->max_x - t->mode->min_x),
                    (s.y - t->mode->min_y) * (gfx_h - 1) / (t->mode->max_y - t->mode->min_y),
                    (s.buttons & 1 ? BTN_LEFT : 0) | (s.buttons & 2 ? BTN_RIGHT : 0), 0);
    }
    if (ps2) ps2_take(true), ps2_poll();
}

// ---------------------------------------------------------------- 오류: CPU 예외를 가로채 오류 화면으로 보냄

extern char __ImageBase[];
void fault_0(void), fault_6(void), fault_13(void), fault_14(void), crashed(void);
u64 fault_where, fault_no;
#define FAULT(n, push) "fault_" #n ":\n" push "movq $" #n ", fault_no(%rip)\n jmp fault_all\n"
asm(FAULT(0, "pushq $0\n") FAULT(6, "pushq $0\n") FAULT(13, "") FAULT(14, "")
    "fault_all:\n movq 8(%rsp), %rax\n movq %rax, fault_where(%rip)\n"
    "leaq crashed(%rip), %rax\n movq %rax, 8(%rsp)\n"   // 되돌아갈 곳을 crashed()로 바꿈
    "andq $-16, 32(%rsp)\n subq $40, 32(%rsp)\n addq $8, %rsp\n iretq\n");

struct gate { u16 lo, sel; u8 stack, type; u16 mid; u32 hi, zero; };
static struct gate idt[256];

static void faults_init(void)
{
    struct { u16 limit; u64 base; } __attribute__((packed)) t;
    asm volatile("sidt %0" : "=m"(t));
    memcpy(idt, (void *)t.base, imin(t.limit + 1, sizeof idt));
    static void (*const entry[])(void) = { fault_0, fault_6, fault_13, fault_14 };
    static const u8 no[] = { 0, 6, 13, 14 };
    for (int i = 0; i < 4; i++) {
        u64 a = (u64)entry[i];
        struct gate *g = &idt[no[i]];
        g->lo = a, g->mid = a >> 16, g->hi = a >> 32, g->type = 0x8E, g->stack = 0;
    }
    t.limit = sizeof idt - 1;
    t.base = (u64)idt;
    asm volatile("lidt %0" : : "m"(t));
}

void panic(const char *what, u32 where)
{
    char line[120];
    fmt(line, sizeof line, "오류: %s  (위치 0x%08x)", what, where);
    serial_write("PANIC ");
    serial_write(line);
    serial_write("\n");
    if (gfx_w) ui_full_message("SonogonOS에 문제가 생겨 멈췄습니다", line, "아무 키나 누르면 다시 시작합니다."), screen_flush();
    struct key_data k;
    while (key_read(&k)) { }
    for (;;) {
        bs->stall(10000);
        if (key_read(&k) && (k.key.scan || k.key.ch)) sys_reboot();
    }
}

void crashed(void)
{
    panic(fault_no == 0 ? "0으로 나누기" : fault_no == 6 ? "잘못된 명령어" : fault_no == 13 ? "보호 오류" : "페이지 오류",
          (u32)(fault_where - (u64)__ImageBase));
}

// ---------------------------------------------------------------- 시작

static bool memory_init(void)
{
    u64 size = 0, key, piece, total = 0, at = 0, bytes;
    u32 version;
    bs->memory_map(&size, NULL, &key, &piece, &version);
    size += 16 * 1024;
    u8 *map;
    if (!bs->alloc(LOADER_DATA, size, (void **)&map)) {
        if (!bs->memory_map(&size, map, &key, &piece, &version))
            for (u64 i = 0; i + piece <= size; i += piece) {
                struct memory_piece *m = (struct memory_piece *)(map + i);
                if (m->type != 0 && m->type != 11 && m->type != 12 && m->type != 13) total += m->pages;
            }
        bs->free(map);
    }
    for (bytes = 256 << 20; bytes >= 32 << 20; bytes /= 2)
        if (!bs->alloc_pages(0, LOADER_DATA, bytes >> 12, &at)) break;
    if (bytes < 32 << 20) return false;
    mem_init((void *)at, (void *)(at + bytes), (u32)(total * 4), 1024);
    return true;
}

status efi_main(handle image, struct system_table *table)
{
    sys = table;
    bs = sys->boot;
    bs->watchdog(0, 0, 0, NULL);
    if (cpu_virtual()) serial_init();
    int w, h;
    if (!memory_init() || !screen_init(&w, &h)) return (status)1 << 63 | 3;
    if (sys->out) sys->out->enable_cursor(sys->out, false);
    pixels = kmalloc(w * h * 4);
    big = zoom > 1 ? kmalloc(w * h * 4 * zoom * zoom) : pixels;
    if (!pixels || !big) return (status)1 << 63 | 9;

    u64 t = rdtsc();
    bs->stall(20000);
    tsc_per_ms = (rdtsc() - t) / 20;
    if (!tsc_per_ms) tsc_per_ms = 1;
    tsc_start = rdtsc();

    faults_init();
    keys_init();
    pointers_init();
    if (!os_start(w, h)) return (status)1 << 63 | 9;
    if (arrows_move) wm_notice("마우스를 찾지 못했습니다. 방향키 = 움직이기, Enter = 누르기, F5 = 끄기");

    handle timer;
    bs->create_event(EVENT_TIMER, 0, NULL, NULL, &timer);
    bs->set_timer(timer, TIMER_PERIODIC, 80000);     // 8ms
    for (;;) {
        ticks_ms = (u32)((rdtsc() - tsc_start) / tsc_per_ms);
        os_step();
        screen_flush();
        u64 which;
        if (bs->wait(1, &timer, &which)) bs->stall(5000);
    }
}
