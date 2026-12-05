#ifndef TZ_MUTF8_H
#define TZ_MUTF8_H
#include <stddef.h>
#include <stdint.h>

/* Returns 1 on valid Modified UTF-8; output is UTF-8 bytes, not NUL-terminated. */
int tz_mutf8_decode(const uint8_t *input, size_t input_len, char *output,
                    size_t output_cap, size_t *output_len);
/* On malformed input, returns lowercase hex bytes and sets *is_hex = 1. */
int tz_mutf8_decode_or_hex(const uint8_t *input, size_t input_len, char *output,
                           size_t output_cap, size_t *output_len, int *is_hex);
#endif
