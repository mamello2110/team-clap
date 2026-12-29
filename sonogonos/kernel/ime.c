#include "ime.h"

bool ime_hangul;
static int cho = -1, jung = -1, jong;                // jong 0 = 받침 없음

enum { V = 100 };                                    // V + n = 모음 n
static const u8 lower[26] = {
    6, V + 17, 14, 11, 3, 5, 18, V + 8, V + 2, V + 4, V + 0, V + 20, V + 18,
    V + 13, V + 1, V + 5, 7, 0, 2, 9, V + 6, 17, 12, 16, V + 12, 15,
};
static const u8 cho_to_jong[19] = { 1, 2, 4, 7, 0, 8, 16, 17, 0, 19, 20, 21, 22, 0, 23, 24, 25, 26, 27 };
static const u16 cho_char[19] = {
    0x3131, 0x3132, 0x3134, 0x3137, 0x3138, 0x3139, 0x3141, 0x3142, 0x3143, 0x3145,
    0x3146, 0x3147, 0x3148, 0x3149, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E,
};
static const u8 jung_pairs[][3] = {                  // ㅗ+ㅏ=ㅘ ...
    { 8, 0, 9 }, { 8, 1, 10 }, { 8, 20, 11 }, { 13, 4, 14 }, { 13, 5, 15 }, { 13, 20, 16 }, { 18, 20, 19 },
};
static const u8 jong_pairs[][3] = {                  // 받침 + 첫소리 = 겹받침
    { 1, 9, 3 }, { 4, 12, 5 }, { 4, 18, 6 }, { 8, 0, 9 }, { 8, 6, 10 }, { 8, 7, 11 },
    { 8, 9, 12 }, { 8, 16, 13 }, { 8, 17, 14 }, { 8, 18, 15 }, { 17, 9, 18 },
};

u32 ime_preedit(void)
{
    if (cho >= 0 && jung >= 0) return 0xAC00 + (cho * 21 + jung) * 28 + jong;
    if (cho >= 0) return cho_char[cho];
    if (jung >= 0) return 0x314F + jung;
    return 0;
}

u32 ime_flush(void)
{
    u32 c = ime_preedit();
    cho = jung = -1;
    jong = 0;
    return c;
}

static u32 consonant(int c)
{
    if (cho >= 0 && jung >= 0) {
        if (!jong && cho_to_jong[c]) { jong = cho_to_jong[c]; return 0; }
        for (int i = 0; jong && i < COUNT(jong_pairs); i++)
            if (jong_pairs[i][0] == jong && jong_pairs[i][1] == c) { jong = jong_pairs[i][2]; return 0; }
    }
    u32 done = ime_flush();
    cho = c;
    return done;
}

static u32 vowel(int v)
{
    if (jong) {                                      // 받침을 떼어 다음 글자의 첫소리로
        int next = -1;
        for (int i = 0; i < COUNT(jong_pairs); i++)
            if (jong_pairs[i][2] == jong) { jong = jong_pairs[i][0]; next = jong_pairs[i][1]; break; }
        for (int i = 0; next < 0; i++)
            if (cho_to_jong[i] == jong) { next = i; jong = 0; }
        u32 done = ime_flush();
        cho = next;
        jung = v;
        return done;
    }
    if (jung < 0) { jung = v; return 0; }
    for (int i = 0; i < COUNT(jung_pairs); i++)
        if (jung_pairs[i][0] == jung && jung_pairs[i][1] == v) { jung = jung_pairs[i][2]; return 0; }
    u32 done = ime_flush();
    jung = v;
    return done;
}

u32 ime_feed(char key, bool shift)
{
    int k = lower[key - 'a'];
    if (shift) switch (key) {
        case 'q': k = 8; break;
        case 'w': k = 13; break;
        case 'e': k = 4; break;
        case 'r': k = 1; break;
        case 't': k = 10; break;
        case 'o': k = V + 3; break;
        case 'p': k = V + 7; break;
    }
    return k >= V ? vowel(k - V) : consonant(k);
}

bool ime_backspace(void)
{
    if (!ime_preedit()) return false;
    if (jong) {
        for (int i = 0; i < COUNT(jong_pairs); i++)
            if (jong_pairs[i][2] == jong) { jong = jong_pairs[i][0]; return true; }
        jong = 0;
    } else if (jung >= 0) {
        for (int i = 0; i < COUNT(jung_pairs); i++)
            if (jung_pairs[i][2] == jung) { jung = jung_pairs[i][0]; return true; }
        jung = -1;
    } else cho = -1;
    return true;
}
