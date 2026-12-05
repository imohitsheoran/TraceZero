#ifndef TZ_JSON_OUT_H
#define TZ_JSON_OUT_H
#include <stddef.h>
#include <stdint.h>

typedef int (*TzJsonWriteFn)(void *context, const uint8_t *bytes, size_t length);
typedef struct {
    unsigned kind;
    int first;
    int expect_value;
    char last_key[128];
    size_t last_key_len;
} TzJsonFrame;
typedef struct {
    TzJsonWriteFn write;
    void *context;
    TzJsonFrame stack[32];
    size_t depth;
    int root_written;
    int err;
} TzJsonWriter;

void tz_json_init(TzJsonWriter *writer, TzJsonWriteFn sink, void *context);
int tz_json_begin_object(TzJsonWriter *writer);
int tz_json_end_object(TzJsonWriter *writer);
int tz_json_begin_array(TzJsonWriter *writer);
int tz_json_end_array(TzJsonWriter *writer);
int tz_json_key(TzJsonWriter *writer, const char *key);
int tz_json_string(TzJsonWriter *writer, const char *value, size_t length);
int tz_json_bytes_or_hex(TzJsonWriter *writer, const uint8_t *bytes, size_t length);
int tz_json_u64_string(TzJsonWriter *writer, uint64_t value);
int tz_json_hex_u64_string(TzJsonWriter *writer, uint64_t value);
int tz_json_u32_number(TzJsonWriter *writer, uint32_t value);
int tz_json_bool(TzJsonWriter *writer, int value);
int tz_json_null(TzJsonWriter *writer);
int tz_json_finish(TzJsonWriter *writer);
#endif
