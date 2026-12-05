#include "tz_vec.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void tz_vec_init(TzVec *v, size_t elem_size, size_t max_items) {
    if (v == NULL) return;
    v->data = NULL; v->len = 0u; v->cap = 0u;
    v->elem_size = elem_size; v->max_items = max_items;
    v->err = (elem_size == 0u);
}
int tz_vec_push(TzVec *v, const void *item) {
    if (v == NULL || v->err || item == NULL) return 0;
    if (v->len >= v->max_items) { v->err = 1; return 0; }
    if (v->len == v->cap) {
        size_t next;
        void *data;
        if (v->cap == 0u) next = v->max_items < 8u ? v->max_items : 8u;
        else if (v->cap > SIZE_MAX / 2u) next = v->max_items;
        else next = v->cap * 2u;
        if (next > v->max_items) next = v->max_items;
        if (next <= v->cap || next > SIZE_MAX / v->elem_size) { v->err = 1; return 0; }
        data = realloc(v->data, next * v->elem_size);
        if (data == NULL) { v->err = 1; return 0; }
        v->data = data; v->cap = next;
    }
    memcpy((unsigned char *)v->data + v->len * v->elem_size, item, v->elem_size);
    v->len++;
    return 1;
}
void *tz_vec_at(TzVec *v, size_t index) {
    if (v == NULL || index >= v->len || v->elem_size == 0u) return NULL;
    return (unsigned char *)v->data + index * v->elem_size;
}
void tz_vec_free(TzVec *v) {
    if (v == NULL) return;
    free(v->data); v->data = NULL; v->len = 0u; v->cap = 0u; v->err = 0;
}
