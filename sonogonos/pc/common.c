// BIOS로 켰을 때와 UEFI로 켰을 때 모두 쓰는 것
#include "pc.h"

bool cpu_virtual(void)                               // 가상 PC 안인지
{
    u32 a, b, c, d;
    asm volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
    return c >> 31;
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

void serial_init(void)
{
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
