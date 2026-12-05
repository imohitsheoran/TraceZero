#include "tz_jvm_class.h"
#include <stddef.h>
#include <stdint.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    TzJvmClass parsed;
    if (size > 64u * 1024u * 1024u) return 0;
    if (tz_jvm_parse_class(data, size, &parsed) == TZ_JVM_OK) {
        tz_jvm_class_free(&parsed);
    }
    return 0;
}
