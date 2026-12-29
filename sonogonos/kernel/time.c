// 시계: 보통은 메인보드 시계(CMOS)를 읽습니다. 웹 에뮬레이터(v86)는 CMOS가
// UTC라서, VMware 방식의 시간 조회가 시간대까지 알려 주면 그쪽을 씁니다.
#include "sys.h"

static bool host_clock;

static u8 cmos(u8 reg) { outb(0x70, reg); return inb(0x71); }

int days_in_month(int y, int m)
{
    static const u8 d[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return m == 2 && (y % 4 == 0 && (y % 100 || y % 400 == 0)) ? 29 : d[m - 1];
}

int weekday(int y, int m, int d)
{
    static const u8 t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if (m < 3) y--;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

static bool host_time(u32 *seconds, i32 *zone_minutes)
{
    u32 a = 0x564D5868, b = 0, c = 23, d = 0x5658;
    asm volatile("inl %%dx, %%eax" : "+a"(a), "+b"(b), "+c"(c), "+d"(d));
    *seconds = a;
    *zone_minutes = d;
    return a != 0xFFFFFFFF && a > 1600000000u && (i32)d >= -720 && (i32)d <= 840;
}

void time_init(void)
{
    u32 s;
    i32 z;
    host_clock = host_time(&s, &z);
}

void time_now(struct datetime *t)
{
    u32 s;
    i32 zone;
    if (host_clock && host_time(&s, &zone)) {
        s += zone * 60;
        u32 days = s / 86400, rest = s % 86400;
        t->hour = rest / 3600;
        t->min = rest / 60 % 60;
        t->sec = rest % 60;
        t->year = 1970;
        for (;; t->year++) {
            u32 n = 337 + days_in_month(t->year, 2);
            if (days < n) break;
            days -= n;
        }
        for (t->mon = 1; days >= (u32)days_in_month(t->year, t->mon); t->mon++)
            days -= days_in_month(t->year, t->mon);
        t->day = days + 1;
    } else {
        // 갱신 도중에 읽지 않도록 같은 값이 두 번 나올 때까지 읽습니다.
        static const u8 regs[] = { 0, 2, 4, 7, 8, 9 };
        u8 v[6], prev[6] = { 0xFF };
        for (int tries = 0; tries < 1000; tries++) {
            if (cmos(0x0A) & 0x80) continue;
            for (int i = 0; i < 6; i++) v[i] = cmos(regs[i]);
            if (!memcmp(v, prev, 6)) break;
            memcpy(prev, v, 6);
        }
        u8 mode = cmos(0x0B);
        bool pm = v[2] & 0x80;
        v[2] &= 0x7F;
        if (!(mode & 4))
            for (int i = 0; i < 6; i++) v[i] = (v[i] >> 4) * 10 + (v[i] & 15);
        if (!(mode & 2)) v[2] = v[2] % 12 + (pm ? 12 : 0);
        *t = (struct datetime){ 2000 + v[5], iclamp(v[4], 1, 12), v[3], v[2], v[1], v[0], 0 };
    }
    t->wday = weekday(t->year, t->mon, t->day);
}
