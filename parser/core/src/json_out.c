#include "tz_json_out.h"
#include <string.h>

#define TZ_JSON_OBJECT 1u
#define TZ_JSON_ARRAY 2u

static int emit(TzJsonWriter *w, const void *bytes, size_t length) {
    if (w == NULL || w->err || w->write == NULL ||
        !w->write(w->context, (const uint8_t *)bytes, length)) {
        if (w != NULL) w->err = 1;
        return 0;
    }
    return 1;
}
static int ch(TzJsonWriter *w, char value) { return emit(w, &value, 1u); }
static int before_value(TzJsonWriter *w) {
    TzJsonFrame *frame;
    if (w == NULL || w->err) return 0;
    if (w->depth == 0u) {
        if (w->root_written) { w->err = 1; return 0; }
        w->root_written = 1;
        return 1;
    }
    frame = &w->stack[w->depth - 1u];
    if (frame->kind == TZ_JSON_OBJECT) {
        if (!frame->expect_value) { w->err = 1; return 0; }
        frame->expect_value = 0;
        return 1;
    }
    if (frame->kind == TZ_JSON_ARRAY) {
        if (!frame->first && !ch(w, ',')) return 0;
        frame->first = 0;
        return 1;
    }
    w->err = 1;
    return 0;
}
static int write_escaped(TzJsonWriter *w, const uint8_t *value, size_t length) {
    static const char hex[] = "0123456789abcdef";
    size_t i;
    if (!ch(w, '"')) return 0;
    for (i = 0u; i < length; ++i) {
        const uint8_t b = value[i];
        if (b == (uint8_t)'"' || b == (uint8_t)'\\') {
            const char pair[2] = {'\\', (char)b};
            if (!emit(w, pair, sizeof pair)) return 0;
        } else if (b == 8u) { if (!emit(w, "\\b", 2u)) return 0; }
        else if (b == 9u) { if (!emit(w, "\\t", 2u)) return 0; }
        else if (b == 10u) { if (!emit(w, "\\n", 2u)) return 0; }
        else if (b == 12u) { if (!emit(w, "\\f", 2u)) return 0; }
        else if (b == 13u) { if (!emit(w, "\\r", 2u)) return 0; }
        else if (b < 0x20u) {
            const char esc[6] = {'\\','u','0','0',hex[b >> 4],hex[b & 0x0fu]};
            if (!emit(w, esc, sizeof esc)) return 0;
        } else if (!emit(w, &b, 1u)) return 0;
    }
    return ch(w, '"');
}
static int valid_utf8(const uint8_t *s, size_t n) {
    size_t i = 0u;
    while (i < n) {
        uint8_t b = s[i++];
        if (b < 0x80u) continue;
        if (b >= 0xc2u && b <= 0xdfu) {
            if (n - i < 1u || (s[i] & 0xc0u) != 0x80u) return 0;
            i++;
        } else if (b >= 0xe0u && b <= 0xefu) {
            uint8_t b1, b2;
            if (n - i < 2u) return 0;
            b1 = s[i]; b2 = s[i + 1u];
            if ((b1 & 0xc0u) != 0x80u || (b2 & 0xc0u) != 0x80u) return 0;
            if ((b == 0xe0u && b1 < 0xa0u) || (b == 0xedu && b1 >= 0xa0u)) return 0;
            i += 2u;
        } else if (b >= 0xf0u && b <= 0xf4u) {
            uint8_t b1, b2, b3;
            if (n - i < 3u) return 0;
            b1 = s[i]; b2 = s[i + 1u]; b3 = s[i + 2u];
            if ((b1 & 0xc0u) != 0x80u || (b2 & 0xc0u) != 0x80u ||
                (b3 & 0xc0u) != 0x80u) return 0;
            if ((b == 0xf0u && b1 < 0x90u) || (b == 0xf4u && b1 > 0x8fu)) return 0;
            i += 3u;
        } else return 0;
    }
    return 1;
}
static size_t u64_digits(uint64_t value, char out[20]) {
    char reverse[20];
    size_t n = 0u, i;
    do { reverse[n++] = (char)('0' + (value % 10u)); value /= 10u; } while (value != 0u);
    for (i = 0u; i < n; ++i) out[i] = reverse[n - i - 1u];
    return n;
}
void tz_json_init(TzJsonWriter *w, TzJsonWriteFn sink, void *context) {
    if (w == NULL) return;
    memset(w, 0, sizeof *w); w->write = sink; w->context = context;
    if (sink == NULL) w->err = 1;
}
int tz_json_begin_object(TzJsonWriter *w) {
    if (!before_value(w) || w->depth >= 32u || !ch(w, '{')) { if (w) w->err = 1; return 0; }
    w->stack[w->depth].kind = TZ_JSON_OBJECT;
    w->stack[w->depth].first = 1;
    w->stack[w->depth].expect_value = 0;
    w->stack[w->depth].last_key_len = 0u;
    w->depth++;
    return 1;
}
int tz_json_end_object(TzJsonWriter *w) {
    if (w == NULL || w->err || w->depth == 0u ||
        w->stack[w->depth - 1u].kind != TZ_JSON_OBJECT ||
        w->stack[w->depth - 1u].expect_value) { if (w) w->err = 1; return 0; }
    w->depth--;
    return ch(w, '}');
}
int tz_json_begin_array(TzJsonWriter *w) {
    if (!before_value(w) || w->depth >= 32u || !ch(w, '[')) { if (w) w->err = 1; return 0; }
    w->stack[w->depth].kind = TZ_JSON_ARRAY;
    w->stack[w->depth].first = 1;
    w->stack[w->depth].expect_value = 0;
    w->stack[w->depth].last_key_len = 0u;
    w->depth++;
    return 1;
}
int tz_json_end_array(TzJsonWriter *w) {
    if (w == NULL || w->err || w->depth == 0u ||
        w->stack[w->depth - 1u].kind != TZ_JSON_ARRAY) { if (w) w->err = 1; return 0; }
    w->depth--;
    return ch(w, ']');
}
int tz_json_key(TzJsonWriter *w, const char *key) {
    TzJsonFrame *frame;
    size_t len;
    int cmp;
    if (w == NULL || w->err || key == NULL || w->depth == 0u) { if (w != NULL) w->err = 1; return 0; }
    frame = &w->stack[w->depth - 1u];
    if (frame->kind != TZ_JSON_OBJECT || frame->expect_value) { w->err = 1; return 0; }
    len = strlen(key);
    if (len >= sizeof frame->last_key || !valid_utf8((const uint8_t *)key, len)) { w->err = 1; return 0; }
    if (!frame->first) {
        cmp = memcmp(key, frame->last_key, len < frame->last_key_len ? len : frame->last_key_len);
        if (cmp < 0 || (cmp == 0 && len <= frame->last_key_len)) { w->err = 1; return 0; }
    }
    if (!frame->first && !ch(w, ',')) return 0;
    if (!write_escaped(w, (const uint8_t *)key, len) || !ch(w, ':')) return 0;
    memcpy(frame->last_key, key, len);
    frame->last_key[len] = '\0';
    frame->last_key_len = len;
    frame->first = 0;
    frame->expect_value = 1;
    return 1;
}
int tz_json_string(TzJsonWriter *w, const char *value, size_t length) {
    if (value == NULL && length != 0u) { if (w != NULL) w->err = 1; return 0; }
    if (!before_value(w)) return 0;
    return write_escaped(w, (const uint8_t *)value, length);
}
int tz_json_bytes_or_hex(TzJsonWriter *w, const uint8_t *bytes, size_t length) {
    static const char hex[] = "0123456789abcdef";
    size_t i;
    if (bytes == NULL && length != 0u) { if (w) w->err = 1; return 0; }
    if (valid_utf8(bytes, length)) return tz_json_string(w, (const char *)bytes, length);
    if (!tz_json_begin_object(w) || !tz_json_key(w, "hex") || !before_value(w) || !ch(w, '"')) return 0;
    for (i = 0u; i < length; ++i) {
        const char pair[2] = {hex[bytes[i] >> 4], hex[bytes[i] & 0x0fu]};
        if (!emit(w, pair, sizeof pair)) return 0;
    }
    return ch(w, '"') && tz_json_end_object(w);
}
int tz_json_u64_string(TzJsonWriter *w, uint64_t value) {
    char digits[20]; size_t n = u64_digits(value, digits);
    if (!before_value(w)) return 0;
    return write_escaped(w, (const uint8_t *)digits, n);
}
int tz_json_hex_u64_string(TzJsonWriter *w, uint64_t value) {
    static const char hex[] = "0123456789abcdef";
    char digits[18]; size_t n = 0u, i;
    do { digits[17u - n++] = hex[value & 0x0fu]; value >>= 4; } while (value != 0u);
    if (!before_value(w)) return 0;
    if (!ch(w, '"') || !emit(w, "0x", 2u)) return 0;
    for (i = 0u; i < n; ++i) if (!ch(w, digits[18u - n + i])) return 0;
    return ch(w, '"');
}
int tz_json_u32_number(TzJsonWriter *w, uint32_t value) {
    char digits[10]; size_t n = 0u, i;
    do { digits[9u - n++] = (char)('0' + (value % 10u)); value /= 10u; } while (value != 0u);
    if (!before_value(w)) return 0;
    for (i = 0u; i < n; ++i) if (!ch(w, digits[10u - n + i])) return 0;
    return 1;
}
int tz_json_bool(TzJsonWriter *w, int value) {
    if (!before_value(w)) return 0;
    return emit(w, value ? "true" : "false", value ? 4u : 5u);
}
int tz_json_null(TzJsonWriter *w) {
    if (!before_value(w)) return 0;
    return emit(w, "null", 4u);
}
int tz_json_finish(TzJsonWriter *w) {
    if (w == NULL || w->err || w->depth != 0u || !w->root_written) { if (w) w->err = 1; return 0; }
    return 1;
}
