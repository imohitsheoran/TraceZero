#include "tz_vec.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
void tz_vec_init(TzVec *v,size_t elem_size,size_t max_items){if(!v)return;v->data=NULL;v->len=0u;v->cap=0u;v->elem_size=elem_size;v->max_items=max_items;v->err=(elem_size==0u);}
int tz_vec_push(TzVec *v,const void *item){if(!v||v->err||!item)return 0;if(v->len>=v->max_items){v->err=1;return 0;}if(v->len==v->cap){size_t next=v->cap? v->cap*2u:8u;if(next<v->cap||next>v->max_items)next=v->max_items;if(next>SIZE_MAX/v->elem_size){v->err=1;return 0;}void *p=realloc(v->data,next*v->elem_size);if(!p){v->err=1;return 0;}v->data=p;v->cap=next;}memcpy((unsigned char*)v->data+v->len*v->elem_size,item,v->elem_size);v->len++;return 1;}
void *tz_vec_at(TzVec *v,size_t index){if(!v||index>=v->len)return NULL;return (unsigned char*)v->data+index*v->elem_size;}
void tz_vec_free(TzVec *v){if(!v)return;free(v->data);v->data=NULL;v->len=v->cap=0u;v->err=0;}
