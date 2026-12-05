#include "tz_reader.h"
#include <stddef.h>
#include <stdint.h>
int LLVMFuzzerTestOneInput(const uint8_t *data,size_t size){Reader r=rd_init(data,size);while(r.pos<r.len&&!r.err){(void)rd_u1(&r);(void)rd_u16be(&r);(void)rd_u32le(&r);}return 0;}
