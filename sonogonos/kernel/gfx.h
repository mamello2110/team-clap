// 그리기: 모든 그림은 뒤쪽 버퍼에 그린 뒤 gfx_present로 화면에 옮깁니다.
#pragma once
#include "base.h"
#include "../assets/assets_gen.h"

typedef struct { int x, y, w, h; } rect;

static inline bool rect_has(rect r, int x, int y) { return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h; }
rect rect_and(rect a, rect b);                       // 겹치는 부분 (없으면 w = h = 0)
rect rect_or(rect a, rect b);                        // 둘을 감싸는 사각형

enum { FONT_UI, FONT_BOLD, FONT_MONO, FONT_BIG };
enum { LINE_UI = 20, LINE_MONO = 18 };
enum { CURSOR_NONE, CURSOR_ARROW, CURSOR_TEXT, CURSOR_WE, CURSOR_NS, CURSOR_NWSE };

struct glyph { u16 cp; u8 w, h; int8_t x, y; u8 adv; u32 off; };
struct font { const struct glyph *glyphs; u16 count; u8 line; };
struct icon_ref { int id; int size; u32 off; };

extern int gfx_w, gfx_h;
bool gfx_init(int w, int h);                         // 메모리가 모자라면 false
bool gfx_resize(int w, int h);                       // 화면 크기 바꾸기. 모자라면 그대로 두고 false

// 그릴 수 있는 범위(화면 좌표)와 원점. 이후의 좌표는 모두 원점 기준입니다.
void gfx_view(rect clip, int origin_x, int origin_y);
void gfx_unclip(void);
void gfx_target(u32 *px, rect area);                 // 화면의 area 자리를 화면 대신 px에 그림. NULL이면 다시 화면에
rect gfx_push_clip(int x, int y, int w, int h);      // 범위를 더 좁히고 이전 범위를 돌려줌
void gfx_pop_clip(rect old);

u32 gfx_mix(u32 under, u32 over, u32 alpha);         // alpha 0~256
void gfx_fill(int x, int y, int w, int h, u32 color);
void gfx_blend(int x, int y, int w, int h, u32 color, u32 alpha);
void gfx_frame(int x, int y, int w, int h, u32 color);
void gfx_round(int x, int y, int w, int h, int r, u32 color, u32 alpha);
void gfx_round_frame(int x, int y, int w, int h, int r, u32 border, u32 inside);
void gfx_stroke(int x0, int y0, int x1, int y1, int width, u32 color);   // 1/16 픽셀 단위
void gfx_icon(int x, int y, int icon, int size);
void gfx_pixels(int x, int y, int w, int h, const u32 *px);

int gfx_char(int x, int y, u32 cp, int font, u32 color);                 // 다음 글자까지의 너비
int gfx_char_w(u32 cp, int font);
int gfx_text(int x, int y, const char *s, int font, u32 color);
int gfx_text_w(const char *s, int font);
void gfx_text_fit(int x, int y, int max_w, const char *s, int font, u32 color);   // 넘치면 …
void gfx_text_center(int x, int y, int w, int h, const char *s, int font, u32 color);

void gfx_shadow(rect r, u32 alpha);                                      // 화면 좌표
void gfx_layer(const u32 *px, int w, int h, rect to, int r, u32 alpha);  // 그림을 to 크기로 겹침 (r = 모서리 반지름)
rect gfx_shadow_area(rect r);                                            // 그림자까지 포함한 범위
void gfx_corners_save(rect r);                                           // 창 모서리 둥글리기
void gfx_corners_round(rect r, u32 border);
enum { CORNER = 9 };

void gfx_wallpaper_make(u32 accent);
void gfx_wallpaper(rect r);
void gfx_cursor(int shape);
void gfx_cursor_move(int x, int y);
void gfx_present(int x, int y, int w, int h);
