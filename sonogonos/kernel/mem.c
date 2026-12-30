// 메모리: 비어 있는 공간을 잘라서 나눠 주고 돌려받습니다.
#include "sys.h"

struct block { u32 size, used; struct block *prev, *next; } __attribute__((aligned(16)));

u32 mem_total_kb;
static struct block *heap;
static u32 used_bytes, image;

void mem_init(void *start, void *end, u32 total_kb, u32 image_kb)
{
    heap = (struct block *)(((uintptr_t)start + 15) & ~(uintptr_t)15);
    *heap = (struct block){ .size = (u32)((uintptr_t)end - (uintptr_t)heap - sizeof *heap) & ~15u };
    mem_total_kb = total_kb;
    image = image_kb;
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
    if (b->used != 1) panic("잘못된 메모리 해제", (uintptr_t)p);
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

u32 mem_used_kb(void) { return (used_bytes >> 10) + image; }
