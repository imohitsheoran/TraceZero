#include "tz_sha256.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static void to_hex(const uint8_t *x, char *out) {
    static const char digits[] = "0123456789abcdef";
    size_t i;
    for (i = 0u; i < 32u; ++i) { out[2u*i] = digits[x[i] >> 4]; out[2u*i+1u] = digits[x[i] & 15u]; }
    out[64] = '\0';
}
int main(void) {
    uint8_t out[32]; char text[65];
    const char *long_msg = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    uint8_t *million = (uint8_t *)malloc(1000000u);
    assert(million != NULL);
    tz_sha256((const uint8_t *)"", 0u, out); to_hex(out, text);
    assert(strcmp(text, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0);
    tz_sha256((const uint8_t *)"abc", 3u, out); to_hex(out, text);
    assert(strcmp(text, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
    tz_sha256((const uint8_t *)long_msg, strlen(long_msg), out); to_hex(out, text);
    assert(strcmp(text, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0);
    memset(million, 'a', 1000000u);
    tz_sha256(million, 1000000u, out); to_hex(out, text);
    assert(strcmp(text, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") == 0);
    free(million);
    return 0;
}
