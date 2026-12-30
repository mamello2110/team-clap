// 웹 브라우저가 PC 하드웨어 노릇을 하는 부분. web/index.html의 스크립트와 짝을 이룹니다.
#include "../kernel/wm.h"

#define FROM_JS(name) __attribute__((import_module("js"), import_name(name)))
#define TO_JS(name) __attribute__((export_name(name)))

FROM_JS("log") void js_log(const char *s, int n);
FROM_JS("clock") int js_clock(int field);            // 0 = 년 ... 5 = 초
FROM_JS("off") _Noreturn void js_off(int restart);   // 예외를 던져서 돌아오지 않음

extern u8 __heap_base[];
volatile u32 ticks_ms;
static u32 *pixels;                                  // 캔버스에 올릴 RGBA
static rect changed;

void screen_put(int x, int y, const u32 *px, int n)
{
    u32 *dst = pixels + y * gfx_w + x;
    for (int i = 0; i < n; i++) dst[i] = 0xFF000000 | (px[i] & 0xFF) << 16 | (px[i] & 0xFF00) | (px[i] >> 16 & 0xFF);
    changed = rect_or(changed, (rect){ x, y, n, 1 });
}

void input_poll(void) { }                            // 입력은 key, mouse로 바로 들어옴
void cpu_name(char *out, int cap) { strcopy(out, "웹 브라우저 (WebAssembly)", cap); }
void serial_write(const char *s) { js_log(s, strlen(s)); }
void sys_reboot(void) { js_off(1); }
void sys_shutdown(void) { js_off(0); }

void time_now(struct datetime *t)
{
    *t = (struct datetime){ js_clock(0), js_clock(1), js_clock(2), js_clock(3), js_clock(4), js_clock(5), 0 };
    t->wday = weekday(t->year, t->mon, t->day);
}

TO_JS("fault") void fault(void)                      // 앱이 잘못돼 WebAssembly가 멈췄을 때
{
    serial_write("PANIC\n");
    ui_full_message("SonogonOS에 문제가 생겨 멈췄습니다", "앱이 잘못된 동작을 했습니다.", "아무 키나 누르거나 화면을 누르면 다시 시작합니다.");
}

void panic(const char *what, u32 where)
{
    serial_write(what);
    __builtin_trap();
}

TO_JS("start") bool start(int w, int h)
{
    u32 end = __builtin_wasm_memory_size(0) << 16, base = (u32)__heap_base;
    mem_init(__heap_base, (void *)end, end >> 10, base >> 10);
    pixels = kmalloc(w * h * 4);
    return pixels && os_start(w, h);
}

TO_JS("still") void still(void) { theme.still = true; }

TO_JS("resize") bool resize(int w, int h)
{
    u32 *fresh = kmalloc(w * h * 4);
    if (!fresh || !gfx_resize(w, h)) { kfree(fresh); return false; }
    kfree(pixels);
    pixels = fresh;
    input_screen(w, h);
    wm_screen_changed();
    return true;
}

TO_JS("step") const rect *step(u32 ms)               // 화면에서 바뀐 범위
{
    static rect out;
    ticks_ms = ms;
    os_step();
    out = changed;
    changed = (rect){ 0, 0, 0, 0 };
    return &out;
}

TO_JS("pixels") const u32 *get_pixels(void) { return pixels; }
TO_JS("key") void key(int scancode) { input_key(scancode); }
TO_JS("mouse") void mouse(int x, int y, int buttons, int wheel) { input_mouse(x, y, buttons, wheel); }
