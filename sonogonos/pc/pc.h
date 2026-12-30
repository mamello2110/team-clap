// PC 하드웨어: 포트 입출력과 부트로더가 넘겨주는 정보
#pragma once
#include "../kernel/sys.h"

static inline void outb(u16 port, u8 v) { asm volatile("outb %0, %1" : : "a"(v), "Nd"(port)); }
static inline void outw(u16 port, u16 v) { asm volatile("outw %0, %1" : : "a"(v), "Nd"(port)); }
static inline u8 inb(u16 port) { u8 v; asm volatile("inb %1, %0" : "=a"(v) : "Nd"(port)); return v; }

// boot/boot.asm의 BOOTINFO와 같은 배치
struct bootinfo {
    u32 framebuffer;
    u16 pitch, width, height, bpp;
    u16 e820_count, e820_addr;
} __attribute__((packed));

bool cpu_virtual(void);
void serial_init(void);
void cpu_init(void);
void cpu_wait(void);                                 // 다음 인터럽트까지 쉼
void ps2_init(void);
bool ps2_mouse_init(void);                           // 마우스가 대답하면 true
void ps2_take(bool mouse_only);                      // 컨트롤러에 도착한 바이트를 받아 둠
void ps2_poll(void);                                 // 받아 둔 바이트를 해석
bool ps2_waiting(void);                              // 아직 해석하지 않은 입력이 있음
