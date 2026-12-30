// UEFI 규격에서 이 OS가 쓰는 부분만 옮겨 적은 것. 순서와 크기가 규격과 같아야 합니다.
#pragma once
#include "../kernel/base.h"

typedef u64 status;                                  // 0 = 성공, 맨 위 비트가 1이면 오류
typedef void *handle;
struct guid { u32 a; u16 b, c; u8 d[8]; };

struct efi_time { u16 year; u8 mon, day, hour, min, sec, pad; u32 nano; int16_t zone; u8 daylight, pad2; };
struct table_header { u64 signature; u32 revision, size, crc, reserved; };

struct input_key { u16 scan, ch; };
struct text_in {
    status (*reset)(struct text_in *, bool);
    status (*read)(struct text_in *, struct input_key *);
    handle wait;
};
struct key_data { struct input_key key; u32 shift; u8 toggle; };
struct text_in_ex {
    status (*reset)(struct text_in_ex *, bool);
    status (*read)(struct text_in_ex *, struct key_data *);
    handle wait;
    status (*set_state)(struct text_in_ex *, u8 *toggle);
};
struct text_out {
    void *reset, *output, *test, *query_mode, *set_mode, *set_attribute, *clear, *set_cursor;
    status (*enable_cursor)(struct text_out *, bool);
};

struct pointer_state { i32 x, y, z; u8 left, right; };
struct pointer {
    status (*reset)(struct pointer *, bool);
    status (*state)(struct pointer *, struct pointer_state *);
    handle wait;
    struct { u64 x, y, z; u8 left, right; } *mode;   // 1mm에 움직이는 칸 수
};
struct touch_state { u64 x, y, z; u32 buttons; };
struct touch {
    status (*reset)(struct touch *, bool);
    status (*state)(struct touch *, struct touch_state *);
    handle wait;
    struct { u64 min_x, min_y, min_z, max_x, max_y, max_z; u32 attributes; } *mode;
};

struct mode_info { u32 version, width, height, format, masks[4], scanline; };
struct graphics {
    status (*query)(struct graphics *, u32 mode, u64 *size, struct mode_info **);
    status (*set)(struct graphics *, u32 mode);
    status (*blt)(struct graphics *, void *px, u32 op, u64 sx, u64 sy, u64 dx, u64 dy, u64 w, u64 h, u64 stride);
    struct { u32 max, mode; struct mode_info *info; u64 info_size, base, size; } *mode;
};
enum { BLT_TO_SCREEN = 2 };

struct memory_piece { u32 type, pad; u64 start, virt, pages, attribute; };
struct boot_services {
    struct table_header hdr;
    u64 (*raise_tpl)(u64);
    void (*restore_tpl)(u64);
    status (*alloc_pages)(int how, int type, u64 pages, u64 *address);
    void *free_pages;
    status (*memory_map)(u64 *size, void *map, u64 *key, u64 *piece_size, u32 *version);
    status (*alloc)(int type, u64 size, void **);
    status (*free)(void *);
    status (*create_event)(u32 type, u64 tpl, void *notify, void *context, handle *);
    status (*set_timer)(handle, int kind, u64 time);     // 100나노초 단위
    status (*wait)(u64 count, handle *, u64 *index);
    void *signal_event, *close_event, *check_event;
    void *install, *reinstall, *uninstall;
    status (*protocol)(handle, const struct guid *, void **);
    void *reserved, *register_notify;
    void *locate_handle, *locate_path, *install_table;
    void *load_image, *start_image, *exit, *unload_image, *exit_boot_services;
    void *monotonic;
    status (*stall)(u64 microseconds);
    status (*watchdog)(u64 seconds, u64 code, u64 size, void *data);
    status (*connect)(handle, handle *driver, void *path, bool recursive);
    void *disconnect;
    void *open_protocol, *close_protocol, *protocol_info;
    void *protocols_of;
    status (*handles)(int how, const struct guid *, void *key, u64 *count, handle **);
    status (*find)(const struct guid *, void *registration, void **);
};
enum { ALL_HANDLES = 0, BY_PROTOCOL = 2, LOADER_DATA = 2, EVENT_TIMER = (int)0x80000000, TIMER_PERIODIC = 1, TPL_HIGH = 31 };

struct runtime_services {
    struct table_header hdr;
    status (*get_time)(struct efi_time *, void *);
    void *set_time, *get_wakeup, *set_wakeup, *set_virtual, *convert, *get_variable, *next_variable, *set_variable, *next_count;
    void (*reset)(int kind, status, u64 size, void *data);
};
enum { RESET_COLD, RESET_WARM, RESET_OFF };

struct system_table {
    struct table_header hdr;
    u16 *vendor;
    u32 revision;
    handle in_handle;
    struct text_in *in;
    handle out_handle;
    struct text_out *out;
    handle err_handle;
    void *err;
    struct runtime_services *runtime;
    struct boot_services *boot;
};

static const struct guid GRAPHICS = { 0x9042A9DE, 0x23DC, 0x4A38, { 0x96, 0xFB, 0x7A, 0xDE, 0xD0, 0x80, 0x51, 0x6A } };
static const struct guid TEXT_IN_EX = { 0xDD9E7534, 0x7762, 0x4698, { 0x8C, 0x14, 0xF5, 0x85, 0x17, 0xA6, 0x25, 0xAA } };
static const struct guid POINTER = { 0x31878C87, 0x0B75, 0x11D5, { 0x9A, 0x4F, 0x00, 0x90, 0x27, 0x3F, 0xC1, 0x4D } };
static const struct guid TOUCH = { 0x8D59D32B, 0xC655, 0x4AE9, { 0x9B, 0x15, 0xF2, 0x59, 0x04, 0x99, 0x2A, 0x43 } };
