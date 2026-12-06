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

static int emit_utf8(TzJsonWriter *writer, const TzJvmClass *cf,
                     uint16_t index, char *scratch, size_t capacity) {
    size_t length = 0u;
    int is_hex = 0;
    if (!tz_jvm_cp_utf8_decode(cf, index, scratch, capacity, &length, &is_hex))
        return 0;
    if (is_hex) {
        return tz_json_begin_object(writer) &&
               tz_json_key(writer, "hex") &&
               tz_json_string(writer, scratch, length) &&
               tz_json_end_object(writer);
    }
    return tz_json_string(writer, scratch, length);
}

static int emit_attributes(TzJsonWriter *writer, const TzJvmClass *cf,
                           const TzJvmAttribute *attributes, uint16_t count) {
    uint16_t i;
    char name[4096];
    if (!tz_json_begin_array(writer)) return 0;
    for (i = 0u; i < count; ++i) {
        if (!tz_json_begin_object(writer) ||
            !tz_json_key(writer, "length") ||
            !tz_json_u32_number(writer, attributes[i].length) ||
            !tz_json_key(writer, "name") ||
            !emit_utf8(writer, cf, attributes[i].name_index, name, sizeof name) ||
            !tz_json_key(writer, "offset") ||
            !tz_json_u64_string(writer, (uint64_t)attributes[i].data_offset) ||
            !tz_json_end_object(writer)) return 0;
    }
    return tz_json_end_array(writer);
}

static int emit_members(TzJsonWriter *writer, const TzJvmClass *cf,
                        const TzJvmMember *members, uint16_t count) {
    uint16_t i;
    char name[4096], descriptor[4096];
    if (!tz_json_begin_array(writer)) return 0;
    for (i = 0u; i < count; ++i) {
        if (!tz_json_begin_object(writer) ||
            !tz_json_key(writer, "access_flags") ||
            !tz_json_u32_number(writer, members[i].access_flags) ||
            !tz_json_key(writer, "attributes_count") ||
            !tz_json_u32_number(writer, members[i].attribute_count) ||
            !tz_json_key(writer, "descriptor") ||
            !emit_utf8(writer, cf, members[i].descriptor_index,
                       descriptor, sizeof descriptor) ||
            !tz_json_key(writer, "name") ||
            !emit_utf8(writer, cf, members[i].name_index, name, sizeof name) ||
            !tz_json_end_object(writer)) return 0;
    }
    return tz_json_end_array(writer);
}

/*
 * Serialize bounded structural facts. All strings are decoded from the
 * class-file constant pool; malformed MUTF-8 that cannot be represented as
 * Unicode is retained as a hexadecimal object by the shared decoder.
 * Returns bytes written, or zero for invalid input, parse failure, or a
 * short output buffer. Uploaded bytecode is never loaded or executed.
 */
size_t tz_jvm_inspect_json(const uint8_t *data, size_t length,
                           char *output, size_t capacity) {
    TzJvmClass cf;
    TzJsonWriter writer;
    JsonBuffer buffer;
    uint16_t i;
    int ok = 1;

    if (data == NULL || output == NULL || capacity == 0u) return 0u;
    if (tz_jvm_parse_class(data, length, &cf) != TZ_JVM_OK) return 0u;

    buffer.buffer = output;
    buffer.capacity = capacity;
    buffer.length = 0u;
    tz_json_init(&writer, json_buffer_write, &buffer);
    ok = ok && tz_json_begin_object(&writer);
    ok = ok && tz_json_key(&writer, "class_attributes");
    ok = ok && emit_attributes(&writer, &cf, cf.attributes, cf.attributes_count);
    ok = ok && tz_json_key(&writer, "class_name");
    if (cf.this_class == 0u || cf.this_class >= cf.constant_pool_count ||
        cf.constant_pool[cf.this_class].tag != 7u) {
        ok = 0;
    } else {
        ok = ok && emit_utf8(&writer, &cf, cf.constant_pool[cf.this_class].a,
                             (char[4096]){0}, 4096u);
    }
    ok = ok && tz_json_key(&writer, "constant_pool_count");
    ok = ok && tz_json_u32_number(&writer, cf.constant_pool_count);
    ok = ok && tz_json_key(&writer, "fields");
    ok = ok && emit_members(&writer, &cf, cf.fields, cf.fields_count);
    ok = ok && tz_json_key(&writer, "fields_count");
    ok = ok && tz_json_u32_number(&writer, cf.fields_count);
    ok = ok && tz_json_key(&writer, "interfaces");
    ok = ok && tz_json_begin_array(&writer);
    for (i = 0u; ok && i < cf.interface_count; ++i) {
        uint16_t class_index = cf.interfaces[i];
        if (class_index == 0u || class_index >= cf.constant_pool_count ||
            cf.constant_pool[class_index].tag != 7u) {
            ok = 0;
        } else {
            char interface_name[4096];
            ok = emit_utf8(&writer, &cf, cf.constant_pool[class_index].a,
                           interface_name, sizeof interface_name);
        }
    }
    ok = ok && tz_json_end_array(&writer);
    ok = ok && tz_json_key(&writer, "major_version");
    ok = ok && tz_json_u32_number(&writer, cf.major_version);
    ok = ok && tz_json_key(&writer, "methods");
    ok = ok && emit_members(&writer, &cf, cf.methods, cf.methods_count);
    ok = ok && tz_json_key(&writer, "methods_count");
    ok = ok && tz_json_u32_number(&writer, cf.methods_count);
    ok = ok && tz_json_key(&writer, "minor_version");
    ok = ok && tz_json_u32_number(&writer, cf.minor_version);
    ok = ok && tz_json_key(&writer, "status");
    ok = ok && tz_json_string(&writer, "parsed", 6u);
    ok = ok && tz_json_key(&writer, "super_class");
    ok = ok && tz_json_u32_number(&writer, cf.super_class);
    ok = ok && tz_json_key(&writer, "this_class");
    ok = ok && tz_json_u32_number(&writer, cf.this_class);
    ok = ok && tz_json_end_object(&writer) && tz_json_finish(&writer);
    tz_jvm_class_free(&cf);
    return ok ? buffer.length : 0u;
}
