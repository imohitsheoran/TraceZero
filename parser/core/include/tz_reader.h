#ifndef TZ_READER_H
#define TZ_READER_H
#include <stddef.h>
#include <stdint.h>
typedef struct { const uint8_t *p; size_t len; size_t pos; int err; } Reader;
Reader rd_init(const uint8_t *data, size_t len);
uint8_t rd_u1(Reader *r);
uint16_t rd_u16be(Reader *r);
uint32_t rd_u32be(Reader *r);
uint64_t rd_u64be(Reader *r);
uint16_t rd_u16le(Reader *r);
uint32_t rd_u32le(Reader *r);
const uint8_t *rd_bytes(Reader *r, size_t n);
Reader rd_sub(Reader *r, size_t n);
#endif
