// 한글 입력기 (두벌식)
#pragma once
#include "base.h"

extern bool ime_hangul;                              // true = 한글, false = 영문
u32 ime_feed(char key, bool shift);                  // key는 a~z. 완성되어 넘길 글자 또는 0
bool ime_backspace(void);                            // 조합 중인 글자를 한 단계 지움
u32 ime_preedit(void);                               // 조합 중인 글자 (없으면 0)
u32 ime_flush(void);                                 // 조합을 끝내고 그 글자를 돌려줌
