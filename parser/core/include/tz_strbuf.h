#ifndef TZ_STRBUF_H
#define TZ_STRBUF_H
#include <stddef.h>
typedef struct { char *data; size_t len, cap, max_bytes; int err; } TzStrBuf;
void tz_strbuf_init(TzStrBuf *b, size_t max_bytes);
int tz_strbuf_reserve(TzStrBuf *b, size_t additional);
int tz_strbuf_append(TzStrBuf *b, const void *data, size_t len);
int tz_strbuf_append_cstr(TzStrBuf *b, const char *text);
int tz_strbuf_append_char(TzStrBuf *b, char ch);
void tz_strbuf_clear(TzStrBuf *b);
void tz_strbuf_free(TzStrBuf *b);
const char *tz_strbuf_data(const TzStrBuf *b);
#endif
