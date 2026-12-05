#include "tz_mutf8.h"
#include <assert.h>
#include <string.h>
int main(void) {
    const uint8_t nul[] = {'A',0xc0,0x80,'B'};
    const uint8_t smile[] = {0xed,0xa0,0xbd,0xed,0xb8,0x80};
    const uint8_t bad[] = {0xff};
    const uint8_t lone_high[] = {0xed,0xa0,0x80};
    const uint8_t overlong[] = {0xc0,0x81};
    char out[32]; size_t n = 0u; int is_hex = 0;
    assert(tz_mutf8_decode(nul, sizeof nul, out, sizeof out, &n));
    assert(n == 3u && out[0] == 'A' && out[1] == '\0' && out[2] == 'B');
    assert(tz_mutf8_decode(smile, sizeof smile, out, sizeof out, &n));
    assert(n == 4u && (unsigned char)out[0] == 0xf0u);
    assert(!tz_mutf8_decode(bad, sizeof bad, out, sizeof out, &n));
    assert(!tz_mutf8_decode(lone_high, sizeof lone_high, out, sizeof out, &n));
    assert(!tz_mutf8_decode(overlong, sizeof overlong, out, sizeof out, &n));
    assert(tz_mutf8_decode_or_hex(bad, sizeof bad, out, sizeof out, &n, &is_hex));
    assert(is_hex && n == 2u && memcmp(out, "ff", 2u) == 0);
    assert(!tz_mutf8_decode_or_hex(bad, sizeof bad, out, 1u, &n, &is_hex));
    return 0;
}
