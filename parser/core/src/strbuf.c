#include "tz_strbuf.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void tz_strbuf_init(TzStrBuf *b, size_t max_bytes) {
    if (b == NULL) return;
    b->data = NULL; b->len = 0u; b->cap = 0u;
    b->max_bytes = max_bytes == 0u ? SIZE_MAX - 1u : max_bytes;
    b->err = 0;
}
int tz_strbuf_reserve(TzStrBuf *b, size_t additional) {
    size_t need, next;
    char *data;
    if (b == NULL || b->err) return 0;
    if (b->len > b->max_bytes || additional > b->max_bytes - b->len) { b->err = 1; return 0; }
    need = b->len + additional;
    if (need == SIZE_MAX) { b->err = 1; return 0; }
    if (need + 1u <= b->cap) return 1;
    next = b->cap == 0u ? 64u : b->cap;
    while (next < need + 1u) {
        if (next > SIZE_MAX / 2u) { next = need + 1u; break; }
        next *= 2u;
    }
    if (next > b->max_bytes + 1u && b->max_bytes != SIZE_MAX - 1u) next = b->max_bytes + 1u;
    if (next < need + 1u) { b->err = 1; return 0; }
    data = (char *)realloc(b->data, next);
    if (data == NULL) { b->err = 1; return 0; }
    b->data = data; b->cap = next;
    if (b->len == 0u) b->data[0] = '\0';
    return 1;
}
int tz_strbuf_append(TzStrBuf *b, const void *data, size_t len) {
    if (b == NULL || (data == NULL && len != 0u) || !tz_strbuf_reserve(b, len)) return 0;
    if (len != 0u) memcpy(b->data + b->len, data, len);
    b->len += len; b->data[b->len] = '\0';
    return 1;
}
int tz_strbuf_append_cstr(TzStrBuf *b, const char *text) {
    if (text == NULL) { if (b != NULL) b->err = 1; return 0; }
    return tz_strbuf_append(b, text, strlen(text));
}
int tz_strbuf_append_char(TzStrBuf *b, char ch) {
    return tz_strbuf_append(b, &ch, 1u);
}
void tz_strbuf_clear(TzStrBuf *b) {
    if (b == NULL) return;
    b->len = 0u; b->err = 0;
    if (b->data != NULL) b->data[0] = '\0';
}
void tz_strbuf_free(TzStrBuf *b) {
    if (b == NULL) return;
    free(b->data); b->data = NULL; b->len = 0u; b->cap = 0u; b->err = 0;
}
const char *tz_strbuf_data(const TzStrBuf *b) {
    return b == NULL || b->data == NULL ? "" : b->data;
}
