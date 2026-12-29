#include "base.h"

#ifdef __wasm__
void *memcpy(void *dst, const void *src, size_t n) { return __builtin_memcpy(dst, src, n); }   // 명령어 하나로 바뀜
void *memset(void *dst, int c, size_t n) { return __builtin_memset(dst, c, n); }
#else
void *memcpy(void *dst, const void *src, size_t n)
{
    void *d = dst;
    size_t words = n >> 2, rest = n & 3;
    asm volatile("rep movsl" : "+D"(d), "+S"(src), "+c"(words) : : "memory");
    asm volatile("rep movsb" : "+D"(d), "+S"(src), "+c"(rest) : : "memory");
    return dst;
}

void *memset(void *dst, int c, size_t n)
{
    void *d = dst;
    size_t words = n >> 2, rest = n & 3;
    u32 v = (u8)c * 0x01010101u;
    asm volatile("rep stosl" : "+D"(d), "+c"(words) : "a"(v) : "memory");
    asm volatile("rep stosb" : "+D"(d), "+c"(rest) : "a"(v) : "memory");
    return dst;
}
#endif

void *memmove(void *dst, const void *src, size_t n)
{
    u8 *d = dst;
    const u8 *s = src;
    if (d <= s || d >= s + n) return memcpy(dst, src, n);
    while (n--) d[n] = s[n];
    return dst;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const u8 *x = a, *y = b;
    for (size_t i = 0; i < n; i++)
        if (x[i] != y[i]) return x[i] - y[i];
    return 0;
}

size_t strlen(const char *s)
{
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) a++, b++;
    return (u8)*a - (u8)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++)
        if (*a != *b || !*a) return (u8)*a - (u8)*b;
    return 0;
}

bool str_ends(const char *s, const char *tail)
{
    size_t n = strlen(s), t = strlen(tail);
    return n >= t && !strcmp(s + n - t, tail);
}

void strcopy(char *dst, const char *src, int cap)
{
    int n = 0;
    while (src[n] && n < cap - 1) n++;
    while (n > 0 && ((u8)src[n] & 0xC0) == 0x80) n--;
    memmove(dst, src, n);
    dst[n] = 0;
}

int vfmt(char *out, int cap, const char *f, va_list ap)
{
    int n = 0;
#define PUT(c) do { char c_ = (c); if (n < cap - 1) out[n] = c_; n++; } while (0)
    for (; *f; f++) {
        if (*f != '%') { PUT(*f); continue; }
        f++;
        bool left = false, zero = false;
        if (*f == '-') left = true, f++;
        if (*f == '0') zero = true, f++;
        int width = 0;
        while (*f >= '0' && *f <= '9') width = width * 10 + *f++ - '0';

        char tmp[16];
        const char *s = tmp;
        int len = 0;
        if (*f == 'd' || *f == 'u' || *f == 'x') {
            u32 v = va_arg(ap, u32);
            u32 base = *f == 'x' ? 16 : 10;
            bool neg = *f == 'd' && (i32)v < 0;
            if (neg) v = -v;
            char *p = tmp + sizeof tmp;
            do *--p = "0123456789abcdef"[v % base]; while (v /= base);
            if (neg) *--p = '-';
            s = p;
            len = tmp + sizeof tmp - p;
        } else if (*f == 's') {
            s = va_arg(ap, const char *);
            len = strlen(s);
        } else if (*f == 'c') {
            tmp[0] = va_arg(ap, int);
            len = 1;
        } else {
            tmp[0] = *f;
            len = 1;
        }
        if (!left) for (int i = len; i < width; i++) PUT(zero ? '0' : ' ');
        for (int i = 0; i < len; i++) PUT(s[i]);
        if (left) for (int i = len; i < width; i++) PUT(' ');
    }
#undef PUT
    if (cap > 0) out[imin(n, cap - 1)] = 0;
    return imin(n, cap - 1);
}

int fmt(char *out, int cap, const char *f, ...)
{
    va_list ap;
    va_start(ap, f);
    int n = vfmt(out, cap, f, ap);
    va_end(ap);
    return n;
}

u32 utf8_next(const char **sp)
{
    const u8 *s = (const u8 *)*sp;
    u32 c = *s;
    int more = 0;
    if (!c) return 0;
    s++;
    if (c >= 0xF0) c &= 0x07, more = 3;
    else if (c >= 0xE0) c &= 0x0F, more = 2;
    else if (c >= 0xC0) c &= 0x1F, more = 1;
    else if (c >= 0x80) c = 0xFFFD;
    while (more-- > 0) {
        if ((*s & 0xC0) != 0x80) { c = 0xFFFD; break; }
        c = c << 6 | (*s++ & 0x3F);
    }
    *sp = (const char *)s;
    return c;
}

int utf8_put(char *o, u32 c)
{
    if (c < 0x80) { o[0] = c; return 1; }
    if (c < 0x800) { o[0] = 0xC0 | c >> 6; o[1] = 0x80 | (c & 0x3F); return 2; }
    o[0] = 0xE0 | c >> 12;
    o[1] = 0x80 | (c >> 6 & 0x3F);
    o[2] = 0x80 | (c & 0x3F);
    return 3;
}

int utf8_from_u16(char *out, int cap, const u16 *in, int n)
{
    int len = 0;
    for (int i = 0; i < n && len + 3 < cap; i++) len += utf8_put(out + len, in[i]);
    out[len] = 0;
    return len;
}

int utf8_to_u16(u16 *out, int cap, const char *in, int bytes)
{
    const char *end = in + bytes;
    int n = 0;
    while (in < end && n < cap) {
        u32 c = utf8_next(&in);
        if (!c) break;
        if (c == '\r') continue;
        out[n++] = c > 0xFFFF ? 0xFFFD : c;
    }
    return n;
}

u32 isqrt(u32 v)
{
    u32 r = 0, bit = 1u << 30;
    while (bit > v) bit >>= 2;
    for (; bit; bit >>= 2) {
        if (v >= r + bit) v -= r + bit, r = (r >> 1) + bit;
        else r >>= 1;
    }
    return r;
}

static u32 rnd = 0x2545F491;
void random_seed(u32 seed) { rnd ^= seed * 2654435761u; if (!rnd) rnd = 1; }
u32 random(void)
{
    rnd ^= rnd << 13;
    rnd ^= rnd >> 17;
    rnd ^= rnd << 5;
    return rnd;
}

u64 udiv64(u64 v, u32 by, u32 *rem)
{
#ifdef __wasm__
    if (rem) *rem = v % by;
    return v / by;
#else
    u32 hi = v >> 32, lo = v, qhi = hi / by, r = hi % by, qlo;
    asm("divl %4" : "=a"(qlo), "=d"(r) : "a"(lo), "d"(r), "r"(by));
    if (rem) *rem = r;
    return (u64)qhi << 32 | qlo;
#endif
}
