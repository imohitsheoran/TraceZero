#ifndef TZ_MUTF8_H
#define TZ_MUTF8_H
#include <stddef.h>
#include <stdint.h>
int tz_mutf8_decode(const uint8_t *input,size_t input_len,char *output,size_t output_cap,size_t *output_len);
#endif
