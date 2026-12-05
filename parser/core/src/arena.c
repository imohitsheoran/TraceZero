#include "tz_arena.h"
#include <stdint.h>
#include <stdlib.h>

struct TzArenaBlock {
    struct TzArenaBlock *next;
    size_t size;
    max_align_t aligner;
    unsigned char data[];
};

void tz_arena_init(TzArena *a, size_t limit) {
    if (a == NULL) return;
    a->head = NULL; a->used = 0u; a->limit = limit; a->err = 0;
}

void *tz_arena_alloc(TzArena *a, size_t size) {
    TzArenaBlock *block;
    if (a == NULL || a->err) return NULL;
    if (size == 0u) size = 1u;
    if (a->used > a->limit || size > a->limit - a->used ||
        size > SIZE_MAX - sizeof(TzArenaBlock)) {
        a->err = 1;
        return NULL;
    }
    block = (TzArenaBlock *)malloc(sizeof(TzArenaBlock) + size);
    if (block == NULL) { a->err = 1; return NULL; }
    block->next = a->head;
    block->size = size;
    a->head = block;
    a->used += size;
    return block->data;
}

void tz_arena_free(TzArena *a) {
    TzArenaBlock *block;
    if (a == NULL) return;
    block = a->head;
    while (block != NULL) {
        TzArenaBlock *next = block->next;
        free(block);
        block = next;
    }
    a->head = NULL; a->used = 0u; a->err = 0;
}
