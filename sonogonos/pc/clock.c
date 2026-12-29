// 메인보드 시계(CMOS) 읽기
#include "pc.h"

static u8 cmos(u8 reg) { outb(0x70, reg); return inb(0x71); }

void time_now(struct datetime *t)
{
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
    t->wday = weekday(t->year, t->mon, t->day);
}
