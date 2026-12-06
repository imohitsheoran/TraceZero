#include "tz_jvm_class.h"
#include <stdlib.h>
#include <stdint.h>

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#define TZ_KEEPALIVE EMSCRIPTEN_KEEPALIVE
#else
#define TZ_KEEPALIVE
#endif

/*
 * Browser ABI: the caller owns the returned JSON buffer and releases it with
 * tz_jvm_wasm_free. A zero return means invalid class input or serialization
 * failure. The parser never executes the supplied class bytes.
 */
TZ_KEEPALIVE char *tz_jvm_wasm_inspect(const uint8_t *data, size_t length,
                                       size_t *output_length) {
    const size_t capacity = 8u * 1024u * 1024u;
    char *output;
    size_t written;
    if (output_length == NULL || data == NULL || length == 0u ||
        length > 64u * 1024u * 1024u) return NULL;
    *output_length = 0u;
    output = (char *)malloc(capacity);
    if (output == NULL) return NULL;
    written = tz_jvm_inspect_json(data, length, output, capacity);
    if (written == 0u || written >= capacity) {
        free(output);
        return NULL;
    }
    *output_length = written;
    return output;
}

TZ_KEEPALIVE void tz_jvm_wasm_free(void *pointer) {
    free(pointer);
}
