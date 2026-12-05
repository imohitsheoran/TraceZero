#ifndef TZ_VEC_H
#define TZ_VEC_H
#include <stddef.h>
typedef struct { void *data; size_t len,cap,elem_size,max_items; int err; } TzVec;
void tz_vec_init(TzVec *v,size_t elem_size,size_t max_items);
int tz_vec_push(TzVec *v,const void *item);
void *tz_vec_at(TzVec *v,size_t index);
void tz_vec_free(TzVec *v);
#endif
