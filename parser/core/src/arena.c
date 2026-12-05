#include "tz_arena.h"
#include <stdint.h>
#include <stdlib.h>
struct TzArenaBlock { struct TzArenaBlock *next; size_t size; max_align_t aligner; unsigned char data[]; };
void tz_arena_init(TzArena *a,size_t limit){if(a){a->head=NULL;a->used=0u;a->limit=limit;a->err=0;}}
void *tz_arena_alloc(TzArena *a,size_t size){if(!a||a->err)return NULL;if(size==0u)size=1u;if(size>a->limit-a->used||size>SIZE_MAX-sizeof(TzArenaBlock)){a->err=1;return NULL;}TzArenaBlock *b=(TzArenaBlock*)malloc(sizeof(TzArenaBlock)+size);if(!b){a->err=1;return NULL;}b->next=a->head;b->size=size;a->head=b;a->used+=size;return b->data;}
void tz_arena_free(TzArena *a){if(!a)return;TzArenaBlock *b=a->head;while(b){TzArenaBlock *n=b->next;free(b);b=n;}a->head=NULL;a->used=0u;a->err=0;}
