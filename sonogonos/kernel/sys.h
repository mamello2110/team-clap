// 하드웨어: CPU, 메모리, 시계, 전원, 키보드와 마우스
#pragma once
#include "base.h"

// cpu.c
void cpu_init(void);
extern volatile u32 ticks_ms;                        // 켜진 뒤 지난 시간 (1/1000초)
void cpu_name(char *out, int cap);
void cpu_wait(void);                                 // 다음 인터럽트까지 쉼
void serial_write(const char *s);                    // 디버그용 COM1
__attribute__((noreturn)) void sys_reboot(void);
__attribute__((noreturn)) void sys_shutdown(void);
__attribute__((noreturn)) void panic(const char *what, u32 where);

// mem.c
void mem_init(const struct bootinfo *);
void *kmalloc(u32 bytes);                            // 0으로 채워 줌. 모자라면 NULL
void kfree(void *);
extern u32 mem_total_kb;
u32 mem_used_kb(void);

// time.c
struct datetime { int year, mon, day, hour, min, sec, wday; };
void time_init(void);
void time_now(struct datetime *);
int days_in_month(int year, int mon);
int weekday(int year, int mon, int day);             // 0 = 일요일

// input.c
enum {
    K_ESC = 27, K_ENTER = '\n', K_BACK = '\b', K_TAB = '\t',
    K_UP = 0x100, K_DOWN, K_LEFT, K_RIGHT, K_HOME, K_END, K_PGUP, K_PGDN, K_DEL,
    K_WIN, K_HANGUL, K_F1, K_F2, K_F3, K_F4,
};
enum { MOD_SHIFT = 1, MOD_CTRL = 2, MOD_ALT = 4 };
enum { IN_NONE, IN_KEY, IN_MOVE, IN_DOWN, IN_UP, IN_WHEEL };
enum { BTN_LEFT = 1, BTN_RIGHT = 2, BTN_MIDDLE = 4 };

struct input {
    int type;
    int key;                                         // 글자(대소문자 반영) 또는 K_*
    int base;                                        // Shift/CapsLock을 뺀 글자
    int mods;
    int x, y, button, wheel;
};
void input_init(int width, int height);
bool input_next(struct input *);                     // 쌓인 입력을 하나 꺼냄
bool input_pending(void);
void input_irq(void);
extern int mouse_x, mouse_y;
