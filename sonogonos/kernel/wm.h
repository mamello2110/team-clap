// 창 관리자: 창, 작업표시줄, 시작 메뉴, 바탕화면
#pragma once
#include "gfx.h"
#include "ime.h"
#include "sys.h"

enum {
    EV_CHAR,                                         // 글자 입력 (ch)
    EV_KEY,                                          // 특수 키, Ctrl 조합 (key, base, mods)
    EV_PREEDIT,                                      // 조합 중인 한글이 바뀜
    EV_MOVE, EV_DOWN, EV_UP, EV_WHEEL, EV_LEAVE,     // 마우스 (내용 영역 좌표)
    EV_TICK,                                         // 0.1초마다
    EV_FOCUS, EV_BLUR, EV_RESIZE,
};

struct event {
    int type;
    int x, y, button, clicks, wheel;
    int key, base, mods;
    u32 ch;
};

struct window;
struct app {
    const char *name, *id;                           // 화면 이름, 터미널에서 쓰는 이름
    int icon;
    int w, h, min_w, min_h;                          // 내용 영역 크기. min_w가 0이면 크기 고정
    bool text_input;                                 // 한글 입력기를 쓰는 앱
    u32 state_size;
    bool (*open)(struct window *, const char *arg);
    void (*draw)(struct window *);
    void (*event)(struct window *, const struct event *);
    bool (*can_close)(struct window *);              // false면 닫지 않음 (저장 확인 등)
    void (*closed)(struct window *);
};

// 동작 애니메이션: 창은 바로 바뀌고, 화면에 보이는 모습(px)만 잠깐 from에서 to로 따라감
struct motion {
    u32 *px;                                         // 모습. NULL이면 움직이지 않는 중
    int w, h, r;                                     // px의 크기와 모서리 반지름
    rect from, to, shown;
    int a0, a1, alpha;                               // 처음, 끝, 지금의 진하기 (0~256)
    u32 start, ms;
};

struct window {
    const struct app *app;
    void *state;
    char title[96];
    char doc[64];                                    // 열어 둔 파일 이름 (없으면 "")
    int w, h;                                        // 내용 영역 크기
    int hot, down;                                   // ui_buttons가 쓰는 상태 (-1 = 없음)
    int cursor;                                      // 내용 영역에서의 커서 모양
    rect frame, before;                              // 화면에서의 위치, 최대화 전 위치
    rect home;                                       // 화면이 작아져 줄이기 전 위치 (w가 0이면 없음)
    bool maximized, snapped, minimized, closing;
    struct motion motion;
};

struct theme { u32 accent; bool taskbar_left, still; };        // still = 애니메이션 끔
extern struct theme theme;
extern const struct app *const app_list[];
extern const int app_count;

// 색
enum {
    INK = 0x111111, SUB = 0x6B6B66, LINE = 0xDEDED9, PANEL = 0xF4F4F2, WHITE = 0xFFFFFF,
    DARK = 0x1C1C1B, DARK_LINE = 0x3A3A37, DARK_SUB = 0xA9A9A2,
};
enum { TITLE_BAR = 36, TASKBAR = 48 };

void wm_init(void);
void wm_step(void);                                  // 입력 처리, 0.1초 신호, 다시 그리기
void wm_screen_changed(void);                        // gfx_resize 뒤에 부름
struct window *wm_open(const struct app *, const char *arg);
bool wm_open_file(const char *name);                 // 종류에 맞는 앱으로 엶
void wm_close(struct window *);                      // can_close를 묻지 않고 닫음
void wm_title(struct window *, const char *);
void wm_resize(struct window *, int w, int h);        // 내용 영역 크기
void wm_redraw(struct window *);
void wm_redraw_part(struct window *, int x, int y, int w, int h);
bool wm_focused(const struct window *);
void wm_files_changed(void);
void wm_theme_changed(void);
void wm_notice(const char *);                        // 화면 위쪽에 15초 동안 보이는 한 줄 알림

// ui.c: 앱들이 같이 쓰는 부품
struct button { rect r; const char *label; int style; };
enum { BTN_NORMAL, BTN_ACCENT, BTN_FLAT, BTN_ON };
void ui_buttons(struct window *, const struct button *, int n);
int ui_buttons_event(struct window *, const struct button *, int n, const struct event *);   // 눌린 번호 또는 -1

struct field { u16 text[48]; int len, cur; };        // 한 줄 입력칸
void ui_field_set(struct field *, const char *);
void ui_field_get(const struct field *, char *out, int cap);
void ui_field(struct window *, const struct field *, rect, bool active);
bool ui_field_event(struct field *, const struct event *);    // 처리했으면 true

const char *ui_size(char *buf, int cap, u32 bytes);
void ui_full_message(const char *title, const char *line1, const char *line2);   // 화면 전체를 덮는 안내
