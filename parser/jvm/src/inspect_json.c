#include "tz_jvm_class.h"
#include "tz_json_out.h"
#include <string.h>

typedef struct {
    char *buffer;
    size_t capacity;
    size_t length;
} JsonBuffer;

static int json_buffer_write(void *context, const uint8_t *bytes, size_t length) {
    JsonBuffer *out = (JsonBuffer *)context;
    if (out == NULL || bytes == NULL || out->length > out->capacity ||
        length > out->capacity - out->length) return 0;
    memcpy(out->buffer + out->length, bytes, length);
    out->length += length;
    return 1;
}

/*
 * Serialize parser facts into a bounded JSON object.
 * Returns bytes written, or 0 on invalid arguments, parse failure, or
 * insufficient output capacity. The input is parsed as data only.
 */
size_t tz_jvm_inspect_json(const uint8_t *data, size_t length,
                           char *output, size_t capacity) {
    TzJvmClass cf;
    TzJsonWriter writer;
    JsonBuffer buffer;
    char class_name[4096];
    size_t class_name_length = 0u;
    int is_hex = 0;
    uint16_t name_index;
    int ok = 1;

    if (data == NULL || output == NULL || capacity == 0u) return 0u;
    if (tz_jvm_parse_class(data, length, &cf) != TZ_JVM_OK) return 0u;
    if (cf.this_class == 0u || cf.this_class >= cf.constant_pool_count ||
        cf.constant_pool[cf.this_class].tag != 7u) {
        tz_jvm_class_free(&cf);
        return 0u;
    }
    name_index = cf.constant_pool[cf.this_class].a;
    if (!tz_jvm_cp_utf8_decode(&cf, name_index, class_name,
                               sizeof class_name, &class_name_length, &is_hex)) {
        tz_jvm_class_free(&cf);
        return 0u;
    }

    buffer.buffer = output;
    buffer.capacity = capacity;
    buffer.length = 0u;
    tz_json_init(&writer, json_buffer_write, &buffer);
    ok = ok && tz_json_begin_object(&writer);
    ok = ok && tz_json_key(&writer, "class_name");
    if (is_hex) {
        ok = ok && tz_json_begin_object(&writer);
        ok = ok && tz_json_key(&writer, "hex");
        ok = ok && tz_json_string(&writer, class_name, class_name_length);
        ok = ok && tz_json_end_object(&writer);
    } else {
        ok = ok && tz_json_string(&writer, class_name, class_name_length);
    }
    ok = ok && tz_json_key(&writer, "constant_pool_count");
    ok = ok && tz_json_u32_number(&writer, cf.constant_pool_count);
    ok = ok && tz_json_key(&writer, "fields_count");
    ok = ok && tz_json_u32_number(&writer, cf.fields_count);
    ok = ok && tz_json_key(&writer, "major_version");
    ok = ok && tz_json_u32_number(&writer, cf.major_version);
    ok = ok && tz_json_key(&writer, "methods_count");
    ok = ok && tz_json_u32_number(&writer, cf.methods_count);
    ok = ok && tz_json_key(&writer, "minor_version");
    ok = ok && tz_json_u32_number(&writer, cf.minor_version);
    ok = ok && tz_json_key(&writer, "status");
    ok = ok && tz_json_string(&writer, "parsed", 6u);
    ok = ok && tz_json_key(&writer, "this_class");
    ok = ok && tz_json_u32_number(&writer, cf.this_class);
    ok = ok && tz_json_key(&writer, "super_class");
    ok = ok && tz_json_u32_number(&writer, cf.super_class);
    ok = ok && tz_json_end_object(&writer) && tz_json_finish(&writer);
    tz_jvm_class_free(&cf);
    return ok ? buffer.length : 0u;
}
