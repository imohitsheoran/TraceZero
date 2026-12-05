#ifndef TZ_ARENA_H
#define TZ_ARENA_H
#include <stddef.h>
typedef struct TzArenaBlock TzArenaBlock;
typedef struct { TzArenaBlock *head; size_t used; size_t limit; int err; } TzArena;
void tz_arena_init(TzArena *a,size_t limit);
void *tz_arena_alloc(TzArena *a,size_t size);
void tz_arena_free(TzArena *a);
#endif
