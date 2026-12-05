#include "tz_arena.h"
#include "tz_vec.h"
#include <assert.h>
#include <stdint.h>
int main(void){TzArena a;tz_arena_init(&a,32u);void *p=tz_arena_alloc(&a,16u);assert(p!=NULL);assert(tz_arena_alloc(&a,17u)==NULL);assert(a.err);tz_arena_free(&a);assert(a.used==0u);TzVec v;tz_vec_init(&v,sizeof(uint32_t),100u);for(uint32_t i=0;i<100u;i++)assert(tz_vec_push(&v,&i));assert(v.len==100u);assert(*(uint32_t*)tz_vec_at(&v,99u)==99u);assert(!tz_vec_push(&v,&(uint32_t){101u}));tz_vec_free(&v);return 0;}
