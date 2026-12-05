#include "tz_reader.h"
#include <assert.h>
#include <stdint.h>
int main(void) {
    const uint8_t b[] = {0x01,0x23,0x45,0x67,0x89,0xab,0xcd,0xef};
    Reader r = rd_init(b, sizeof b);
    assert(rd_u1(&r) == 1u);
    assert(rd_u16be(&r) == 0x2345u);
    assert(rd_u32be(&r) == 0x6789abcdu);
    assert(!r.err);
    Reader le = rd_init(b, sizeof b);
    assert(rd_u16le(&le) == 0x2301u);
    Reader le32 = rd_init(b, sizeof b);
    assert(rd_u32le(&le32) == 0x67452301u);
    Reader sub_parent = rd_init(b, sizeof b);
    Reader child = rd_sub(&sub_parent, 2u);
    assert(rd_u16be(&child) == 0x0123u);
    assert(rd_u1(&child) == 0u && child.err);
    assert(sub_parent.pos == 2u && !sub_parent.err);
    Reader bad_sub = rd_init(b, 2u);
    (void)rd_sub(&bad_sub, 3u);
    assert(bad_sub.err);
    Reader short_r = rd_init(b, 1u);
    (void)rd_u32be(&short_r);
    assert(short_r.err);
    Reader empty = rd_init(NULL, 0u);
    assert(rd_bytes(&empty, 0u) == NULL && !empty.err);
    (void)rd_u1(&empty);
    assert(empty.err);
    for (size_t n = 0u; n < 256u; ++n) {
        Reader boundary = rd_init(b, n < sizeof b ? n : sizeof b);
        (void)rd_bytes(&boundary, n);
        if (n > sizeof b) assert(boundary.err);
        else assert(!boundary.err);
    }
    for (size_t n = 0u; n < 256u; ++n) {
        Reader overflow = rd_init(b, sizeof b);
        (void)rd_bytes(&overflow, SIZE_MAX - n);
        assert(overflow.err);
    }
    return 0;
}
