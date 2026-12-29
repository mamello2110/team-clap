// 메모리 안의 파일 저장소. 전원을 끄면 사라집니다.
#pragma once
#include "sys.h"

enum { NAME_MAX = 64, FILES_MAX = 64 };

struct file {
    char name[NAME_MAX];
    u8 *data;
    u32 size;
    struct datetime when;
};

extern int fs_count;
extern struct file *fs_files[FILES_MAX];             // 이름순
struct file *fs_find(const char *name);
bool fs_write(const char *name, const void *data, u32 size);   // 있으면 덮어씀
bool fs_delete(const char *name);
void fs_init(void);
