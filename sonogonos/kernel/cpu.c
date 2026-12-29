// CPU 준비(GDT, IDT, 인터럽트), 타이머, 전원, 오류 화면
#include "sys.h"
#include "gfx.h"

struct regs { u32 es, ds, edi, esi, ebp, esp, ebx, edx, ecx, eax, no, err, eip, cs, eflags; };
struct gate { u16 lo, sel; u8 zero, type; u16 hi; } __attribute__((packed));
struct table { u16 limit; u32 base; } __attribute__((packed));

extern const u32 isr_table[48];
volatile u32 ticks_ms;

static const u64 gdt[] = { 0, 0x00CF9A000000FFFFull, 0x00CF92000000FFFFull };
static struct gate idt[256];

enum { TICK_MS = 4 };

void cpu_init(void)
{
    struct table g = { sizeof gdt - 1, (u32)gdt };
    asm volatile("lgdt %0\n ljmp $0x08, $1f\n 1:\n"
                 "mov $0x10, %%ax\n mov %%ax, %%ds\n mov %%ax, %%es\n"
                 "mov %%ax, %%fs\n mov %%ax, %%gs\n mov %%ax, %%ss" : : "m"(g) : "eax", "memory");

    for (int i = 0; i < 48; i++)
        idt[i] = (struct gate){ isr_table[i], 0x08, 0, 0x8E, isr_table[i] >> 16 };
    struct table t = { sizeof idt - 1, (u32)idt };
    asm volatile("lidt %0" : : "m"(t));

    // PIC: IRQ 0~15를 인터럽트 32~47번으로 옮기고 타이머, 키보드, 마우스만 켬
    outb(0x20, 0x11); outb(0xA0, 0x11);
    outb(0x21, 32);   outb(0xA1, 40);
    outb(0x21, 4);    outb(0xA1, 2);
    outb(0x21, 1);    outb(0xA1, 1);
    outb(0x21, 0xF8); outb(0xA1, 0xEF);

    u32 divisor = 1193182 * TICK_MS / 1000;
    outb(0x43, 0x34);
    outb(0x40, divisor);
    outb(0x40, divisor >> 8);

    outb(0x3F9, 0); outb(0x3FB, 0x80); outb(0x3F8, 1); outb(0x3F9, 0);
    outb(0x3FB, 3); outb(0x3FA, 0xC7);
}

void serial_write(const char *s)
{
    for (; *s; s++) {
        for (int i = 0; i < 10000 && !(inb(0x3FD) & 0x20); i++) { }
        outb(0x3F8, *s);
    }
}

void isr_handler(struct regs *r)
{
    static const char *const names[] = {
        "0으로 나누기", "디버그", "NMI", "중단점", "오버플로", "범위 초과", "잘못된 명령어", "FPU 없음",
        "이중 오류", "FPU 세그먼트", "잘못된 TSS", "세그먼트 없음", "스택 오류", "보호 오류", "페이지 오류",
        "예약됨", "FPU 오류", "정렬 오류", "기계 검사", "SIMD 오류",
    };
    if (r->no < 32) panic(r->no < COUNT(names) ? names[r->no] : "알 수 없는 오류", r->eip);

    int irq = r->no - 32;
    if (irq == 0) ticks_ms += TICK_MS;
    if (irq == 1 || irq == 12) input_irq();
    if (irq >= 8) outb(0xA0, 0x20);
    outb(0x20, 0x20);
}

void cpu_wait(void)
{
    asm volatile("cli");
    if (input_pending()) asm volatile("sti");
    else asm volatile("sti; hlt");                   // sti 직후 한 명령은 끼어들 수 없어 안전
}

void cpu_name(char *out, int cap)
{
    u32 a, r[13] = { 0 };
    asm volatile("cpuid" : "=a"(a), "=b"(r[0]), "=c"(r[1]), "=d"(r[2]) : "a"(0x80000000));
    if (a >= 0x80000004 && a < 0x80010000) {
        for (int i = 0; i < 3; i++)
            asm volatile("cpuid" : "=a"(r[i * 4]), "=b"(r[i * 4 + 1]), "=c"(r[i * 4 + 2]), "=d"(r[i * 4 + 3])
                         : "a"(0x80000002 + i));
    } else {
        asm volatile("cpuid" : "=a"(a), "=b"(r[0]), "=d"(r[1]), "=c"(r[2]) : "a"(0));
        r[3] = 0;
    }
    const char *s = (const char *)r;
    while (*s == ' ') s++;
    strcopy(out, *s ? s : "x86", cap);
}

static void full_screen_message(const char *title, const char *line1, const char *line2)
{
    asm volatile("cli");
    gfx_unclip();
    gfx_fill(0, 0, gfx_w, gfx_h, 0x111111);
    int x = gfx_w / 8, y = gfx_h / 3;
    gfx_fill(x, y, 56, 6, 0xFF5B2E);
    gfx_text(x, y + 28, title, FONT_BOLD, 0xFFFFFF);
    gfx_text(x, y + 60, line1, FONT_UI, 0xC9C9C4);
    gfx_text(x, y + 84, line2, FONT_UI, 0xC9C9C4);
    gfx_cursor(CURSOR_NONE);
    gfx_present(0, 0, gfx_w, gfx_h);
}

void sys_reboot(void)
{
    asm volatile("cli");
    for (int i = 0; i < 100000 && (inb(0x64) & 2); i++) { }
    outb(0x64, 0xFE);
    for (volatile int i = 0; i < 10000000; i++) { }
    struct table none = { 0, 0 };                    // 그래도 안 되면 일부러 삼중 오류를 냄
    asm volatile("lidt %0; int3" : : "m"(none));
    for (;;) asm volatile("hlt");
}

void sys_shutdown(void)
{
    asm volatile("cli");
    outw(0x604, 0x2000);                             // QEMU
    outw(0x4004, 0x3400);                            // VirtualBox
    outw(0xB004, 0x2000);                            // Bochs
    full_screen_message("이제 컴퓨터를 꺼도 됩니다", "SonogonOS가 안전하게 종료되었습니다.", "");
    for (;;) asm volatile("hlt");
}

void panic(const char *what, u32 where)
{
    asm volatile("cli");
    char line[120];
    fmt(line, sizeof line, "오류: %s  (위치 0x%08x)", what, where);
    serial_write("PANIC ");
    serial_write(line);
    serial_write("\n");
    if (gfx_w) full_screen_message("SonogonOS에 문제가 생겨 멈췄습니다", line, "아무 키나 누르면 다시 시작합니다.");
    while (inb(0x64) & 1) inb(0x60);
    for (;;) {
        u8 st = inb(0x64);
        if (!(st & 1)) continue;
        u8 v = inb(0x60);
        if (!(st & 0x20) && v < 0x80) sys_reboot();
    }
}
