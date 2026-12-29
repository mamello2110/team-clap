// 메모리: E820 지도를 읽고, 커널 뒤쪽의 빈 공간을 힙으로 씁니다.
#include "sys.h"

struct e820 { u64 base, len; u32 type, ext; } __attribute__((packed));
struct block { u32 size; u32 used; struct block *prev, *next; };   // 16바이트

extern u8 __bss_end[];
u32 mem_total_kb;
static struct block *heap;
static u32 used_bytes;

void mem_init(const struct bootinfo *bi)
{
    const struct e820 *map = (const struct e820 *)(uintptr_t)bi->e820_addr;
    u32 start = ((u32)__bss_end + 15) & ~15u, end = 0;
    u64 total = 0;
    for (int i = 0; i < bi->e820_count; i++) {
        if (map[i].type != 1) continue;
        total += map[i].len;
        u64 top = map[i].base + map[i].len;
        if (map[i].base <= start && top > start) end = top > 0x20000000 ? 0x20000000 : (u32)top;
    }
    mem_total_kb = total >> 10;
    if (end < start + (8 << 20)) panic("메모리가 부족합니다 (32MB 이상 필요)", 0);
    heap = (struct block *)start;
    *heap = (struct block){ .size = (end - start - sizeof *heap) & ~15u };
}

void *kmalloc(u32 bytes)
{
    bytes = (imax(bytes, 1) + 15) & ~15u;
    for (struct block *b = heap; b; b = b->next) {
        if (b->used || b->size < bytes) continue;
        if (b->size >= bytes + sizeof *b + 64) {
            struct block *rest = (struct block *)((u8 *)(b + 1) + bytes);
            *rest = (struct block){ b->size - bytes - sizeof *b, 0, b, b->next };
            if (b->next) b->next->prev = rest;
            b->next = rest;
            b->size = bytes;
        }
        b->used = 1;
        used_bytes += b->size + sizeof *b;
        return memset(b + 1, 0, b->size);
    }
    return NULL;
}

void kfree(void *p)
{
    if (!p) return;
    struct block *b = (struct block *)p - 1;
    if (b->used != 1) panic("잘못된 메모리 해제", (u32)p);
    b->used = 0;
    used_bytes -= b->size + sizeof *b;
    if (b->next && !b->next->used) {
        b->size += sizeof *b + b->next->size;
        b->next = b->next->next;
        if (b->next) b->next->prev = b;
    }
    if (b->prev && !b->prev->used) {
        struct block *a = b->prev;
        a->size += sizeof *b + b->size;
        a->next = b->next;
        if (a->next) a->next->prev = a;
    }
}

u32 mem_used_kb(void) { return (used_bytes + (u32)__bss_end - 0x100000) >> 10; }
