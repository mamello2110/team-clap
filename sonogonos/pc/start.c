// PC에서 켜지는 순서: 부트로더 -> entry.asm -> kmain
#include "pc.h"

struct e820 { u64 base, len; u32 type, ext; } __attribute__((packed));
extern u8 __bss_end[];
static u8 *screen;
static int pitch, bytes_pp;

static void find_memory(const struct bootinfo *bi)   // 커널이 들어 있는 메모리 조각의 나머지를 씀
{
    const struct e820 *map = (const struct e820 *)(uintptr_t)bi->e820_addr;
    u32 start = (u32)__bss_end, end = 0;
    u64 total = 0;
    for (int i = 0; i < bi->e820_count; i++) {
        if (map[i].type != 1) continue;
        total += map[i].len;
        u64 top = map[i].base + map[i].len;
        if (map[i].base <= start && top > start) end = top > 0x20000000 ? 0x20000000 : (u32)top;
    }
    if (end < start + (8 << 20)) panic("메모리가 부족합니다 (32MB 이상 필요)", 0);
    mem_init(__bss_end, (void *)end, total >> 10, (start - 0x100000) >> 10);
}

void screen_put(int x, int y, const u32 *px, int n)
{
    u8 *dst = screen + y * pitch + x * bytes_pp;
    if (bytes_pp == 4) memcpy(dst, px, n * 4);
    else for (; n--; px++, dst += 3) dst[0] = *px, dst[1] = *px >> 8, dst[2] = *px >> 16;
}

void input_poll(void) { ps2_poll(); }

void kmain(const struct bootinfo *bi)
{
    cpu_init();
    find_memory(bi);
    screen = (u8 *)bi->framebuffer;
    pitch = bi->pitch;
    bytes_pp = bi->bpp / 8;
    ps2_init();
    asm volatile("sti");
    if (!os_start(bi->width, bi->height)) panic("화면 버퍼를 만들 메모리가 부족합니다", 0);
    for (;;) {
        os_step();
        cpu_wait();
    }
}
