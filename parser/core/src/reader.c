#include "tz_reader.h"
Reader rd_init(const uint8_t *data, size_t len) { Reader r = {data, len, 0u, 0}; if (data == NULL && len != 0u) r.err = 1; return r; }
static int can_read(Reader *r, size_t n) { if (r == NULL || r->err || r->pos > r->len || n > r->len - r->pos) { if (r != NULL) r->err = 1; return 0; } return 1; }
uint8_t rd_u1(Reader *r) { if (!can_read(r, 1u)) return 0u; return r->p[r->pos++]; }
uint16_t rd_u16be(Reader *r) { uint16_t a = rd_u1(r); uint16_t b = rd_u1(r); return (uint16_t)((a << 8) | b); }
uint32_t rd_u32be(Reader *r) { uint32_t a = rd_u16be(r); uint32_t b = rd_u16be(r); return (a << 16) | b; }
uint64_t rd_u64be(Reader *r) { uint64_t a = rd_u32be(r); uint64_t b = rd_u32be(r); return (a << 32) | b; }
uint16_t rd_u16le(Reader *r) { uint16_t a = rd_u1(r); uint16_t b = rd_u1(r); return (uint16_t)(a | (b << 8)); }
uint32_t rd_u32le(Reader *r) { uint32_t a = rd_u16le(r); uint32_t b = rd_u16le(r); return a | (b << 16); }
const uint8_t *rd_bytes(Reader *r, size_t n) { if (!can_read(r, n)) return NULL; const uint8_t *out = r->p + r->pos; r->pos += n; return out; }
Reader rd_sub(Reader *r, size_t n) { const uint8_t *p = rd_bytes(r, n); if (p == NULL) return rd_init(NULL, 0u); return rd_init(p, n); }
