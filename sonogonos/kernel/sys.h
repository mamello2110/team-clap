// 시스템: 하드웨어, 메모리, 시계, 키보드와 마우스
#pragma once
#include "base.h"

// 하드웨어마다 따로 만드는 것: BIOS는 pc/, UEFI는 uefi/, 웹 브라우저는 web/
extern volatile u32 ticks_ms;                        // 켜진 뒤 지난 시간 (1/1000초)
struct datetime { int year, mon, day, hour, min, sec, wday; };
void time_now(struct datetime *);
void screen_put(int x, int y, const u32 *px, int n); // 화면에 가로 한 줄 내보내기 (0xRRGGBB)
void input_poll(void);                               // 쌓인 입력을 input_key, input_mouse로 넘김
void cpu_name(char *out, int cap);
void serial_write(const char *s);                    // 디버그 기록
__attribute__((noreturn)) void sys_reboot(void);
__attribute__((noreturn)) void sys_shutdown(void);
__attribute__((noreturn)) void panic(const char *what, u32 where);

// main.c
bool os_start(int width, int height);
void os_step(void);                                  // 입력을 처리하고 바뀐 곳을 그림

// mem.c
void mem_init(void *start, void *end, u32 total_kb, u32 image_kb);
void *kmalloc(u32 bytes);                            // 0으로 채워 줌. 모자라면 NULL
void kfree(void *);
extern u32 mem_total_kb;
u32 mem_used_kb(void);

// time.c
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
void input_screen(int width, int height);            // 마우스가 다닐 수 있는 범위
void input_key(u8 scancode);                         // PC 키보드 신호(스캔코드 세트 1) 한 바이트
void input_press(int key, int base, int mods);       // 이미 해석된 키 (UEFI). key가 0이면 mods만 바꿈
void input_mouse(int x, int y, int buttons, int wheel);
bool input_next(struct input *);                     // 쌓인 입력을 하나 꺼냄
bool input_pending(void);
extern int mouse_x, mouse_y;
