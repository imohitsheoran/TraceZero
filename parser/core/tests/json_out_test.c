#include "tz_json_out.h"
#include "tz_strbuf.h"
#include <assert.h>
#include <string.h>
static int sink(void *ctx, const uint8_t *bytes, size_t len) {
    return tz_strbuf_append((TzStrBuf *)ctx, bytes, len);
}
int main(void) {
    TzStrBuf out;
    TzJsonWriter w;
    const uint8_t invalid[] = {0xffu, 0x00u};
    const char expected[] = "{\"a\":\"line\\n\",\"bytes\":{\"hex\":\"ff00\"},\"count\":\"18446744073709551615\",\"z\":7}";
    tz_strbuf_init(&out, 1024u);
    tz_json_init(&w, sink, &out);
    assert(tz_json_begin_object(&w));
    assert(tz_json_key(&w, "a"));
    assert(tz_json_string(&w, "line\n", 5u));
    assert(tz_json_key(&w, "bytes"));
    assert(tz_json_bytes_or_hex(&w, invalid, sizeof invalid));
    assert(tz_json_key(&w, "count"));
    assert(tz_json_u64_string(&w, UINT64_MAX));
    assert(tz_json_key(&w, "z"));
    assert(tz_json_u32_number(&w, 7u));
    assert(tz_json_end_object(&w));
    assert(tz_json_finish(&w));
    assert(strcmp(tz_strbuf_data(&out), expected) == 0);
    tz_strbuf_clear(&out);
    tz_json_init(&w, sink, &out);
    assert(tz_json_begin_object(&w));
    assert(tz_json_key(&w, "z"));
    assert(tz_json_bool(&w, 1));
    assert(!tz_json_key(&w, "a"));
    assert(w.err);
    tz_strbuf_free(&out);
    return 0;
}
