// OS의 시작: 바탕화면을 띄우고, 하드웨어(pc/ 또는 web/)가 os_step을 계속 부릅니다.
#include "fs.h"
#include "wm.h"

extern const struct app app_files, app_notepad, app_terminal, app_calc, app_paint, app_mines, app_settings;
const struct app *const app_list[] = {
    &app_files, &app_notepad, &app_terminal, &app_calc, &app_paint, &app_mines, &app_settings,
};
const int app_count = COUNT(app_list);

bool os_start(int width, int height)
{
    if (!gfx_init(width, height)) return false;
    input_screen(width, height);
    input_mouse(width / 2, height / 2, 0, 0);
    fs_init();
    wm_init();
    wm_open_file("환영합니다.txt");
    serial_write("SonogonOS ready\n");
    return true;
}

void os_step(void) { wm_step(); }
