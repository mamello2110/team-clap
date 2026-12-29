// 어디서나 쓰는 기본 자료형, 포트 입출력, 문자열 함수
#pragma once
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t i32;

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static inline int iclamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static inline void outb(u16 port, u8 v) { asm volatile("outb %0, %1" : : "a"(v), "Nd"(port)); }
static inline void outw(u16 port, u16 v) { asm volatile("outw %0, %1" : : "a"(v), "Nd"(port)); }
static inline u8 inb(u16 port) { u8 v; asm volatile("inb %1, %0" : "=a"(v) : "Nd"(port)); return v; }

// boot/boot.asm의 BOOTINFO와 같은 배치
struct bootinfo {
    u32 framebuffer;
    u16 pitch, width, height, bpp;
    u16 e820_count, e820_addr;
} __attribute__((packed));

void *memcpy(void *dst, const void *src, size_t n);
void *memmove(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
bool str_ends(const char *s, const char *tail);
void strcopy(char *dst, const char *src, int cap);   // 항상 0으로 끝나고, 한글 중간을 자르지 않음

// %d %u %x %s %c %% 와 너비(%5d, %02d, %-8s)만 지원하는 작은 snprintf
int fmt(char *out, int cap, const char *f, ...);
int vfmt(char *out, int cap, const char *f, va_list ap);

u32 utf8_next(const char **s);                       // 한 글자 읽고 포인터를 옮김. 끝이면 0
int utf8_put(char *out, u32 cp);                     // 쓴 바이트 수
int utf8_from_u16(char *out, int cap, const u16 *in, int n);
int utf8_to_u16(u16 *out, int cap, const char *in, int bytes);

u32 isqrt(u32 v);
u32 random(void);
void random_seed(u32 seed);
u64 udiv64(u64 v, u32 by, u32 *rem);
