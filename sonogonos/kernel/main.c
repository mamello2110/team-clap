// 커널의 시작: 장치를 준비하고 바탕화면을 띄웁니다.
#include "fs.h"
#include "wm.h"

extern const struct app app_files, app_notepad, app_terminal, app_calc, app_paint, app_mines, app_settings;
const struct app *const app_list[] = {
    &app_files, &app_notepad, &app_terminal, &app_calc, &app_paint, &app_mines, &app_settings,
};
const int app_count = COUNT(app_list);

void kmain(const struct bootinfo *bi)
{
    cpu_init();
    mem_init(bi);
    if (!gfx_init(bi)) panic("화면 버퍼를 만들 메모리가 부족합니다", 0);
    time_init();
    input_init(gfx_w, gfx_h);
    asm volatile("sti");
    fs_init();
    serial_write("SonogonOS ready\n");
    wm_open_file("환영합니다.txt");
    wm_run();
}
