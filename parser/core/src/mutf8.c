#include "tz_mutf8.h"

static int emit_utf8(uint32_t cp, char *out, size_t cap, size_t *used) {
    size_t need = cp <= 0x7fu ? 1u : cp <= 0x7ffu ? 2u : cp <= 0xffffu ? 3u : 4u;
    if (*used > cap || need > cap - *used) return 0;
    if (need == 1u) out[(*used)++] = (char)cp;
    else if (need == 2u) {
        out[(*used)++] = (char)(0xc0u | (cp >> 6));
        out[(*used)++] = (char)(0x80u | (cp & 0x3fu));
    } else if (need == 3u) {
        out[(*used)++] = (char)(0xe0u | (cp >> 12));
        out[(*used)++] = (char)(0x80u | ((cp >> 6) & 0x3fu));
        out[(*used)++] = (char)(0x80u | (cp & 0x3fu));
    } else {
        out[(*used)++] = (char)(0xf0u | (cp >> 18));
        out[(*used)++] = (char)(0x80u | ((cp >> 12) & 0x3fu));
        out[(*used)++] = (char)(0x80u | ((cp >> 6) & 0x3fu));
        out[(*used)++] = (char)(0x80u | (cp & 0x3fu));
    }
    return 1;
}

int tz_mutf8_decode(const uint8_t *in, size_t len, char *out,
                    size_t cap, size_t *out_len) {
    size_t i = 0u, used = 0u;
    if (out_len != NULL) *out_len = 0u;
    if ((in == NULL && len != 0u) || out == NULL || out_len == NULL) return 0;
    while (i < len) {
        uint32_t cp;
        const uint8_t b = in[i++];
        if (b == 0u) return 0;
        if (b < 0x80u) cp = b;
        else if ((b & 0xe0u) == 0xc0u) {
            if (len - i < 1u || (in[i] & 0xc0u) != 0x80u) return 0;
            cp = ((uint32_t)(b & 0x1fu) << 6) | (in[i++] & 0x3fu);
            if (cp != 0u && cp < 0x80u) return 0;
        } else if ((b & 0xf0u) == 0xe0u) {
            if (len - i < 2u || (in[i] & 0xc0u) != 0x80u ||
                (in[i + 1u] & 0xc0u) != 0x80u) return 0;
            cp = ((uint32_t)(b & 0x0fu) << 12) |
                 ((uint32_t)(in[i] & 0x3fu) << 6) | (in[i + 1u] & 0x3fu);
            i += 2u;
            if (cp < 0x800u) return 0;
        } else return 0;

        if (cp >= 0xd800u && cp <= 0xdbffu) {
            uint32_t low;
            if (len - i < 3u || in[i] != 0xedu ||
                (in[i + 1u] & 0xf0u) != 0xb0u ||
                (in[i + 2u] & 0xc0u) != 0x80u) return 0;
            low = ((uint32_t)(in[i] & 0x0fu) << 12) |
                  ((uint32_t)(in[i + 1u] & 0x3fu) << 6) |
                  (in[i + 2u] & 0x3fu);
            if (low < 0xdc00u || low > 0xdfffu) return 0;
            i += 3u;
            cp = 0x10000u + ((cp - 0xd800u) << 10) + (low - 0xdc00u);
        } else if (cp >= 0xdc00u && cp <= 0xdfffu) return 0;
        if (!emit_utf8(cp, out, cap, &used)) return 0;
    }
    *out_len = used;
    return 1;
}

int tz_mutf8_decode_or_hex(const uint8_t *in, size_t len, char *out,
                           size_t cap, size_t *out_len, int *is_hex) {
    static const char digits[] = "0123456789abcdef";
    size_t i;
    if (out_len == NULL || is_hex == NULL || out == NULL || (in == NULL && len != 0u)) return 0;
    *out_len = 0u; *is_hex = 0;
    if (tz_mutf8_decode(in, len, out, cap, out_len)) return 1;
    if (len > cap / 2u) return 0;
    for (i = 0u; i < len; ++i) {
        out[2u * i] = digits[in[i] >> 4];
        out[2u * i + 1u] = digits[in[i] & 0x0fu];
    }
    *out_len = len * 2u; *is_hex = 1;
    return 1;
}
