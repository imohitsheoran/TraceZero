#include "tz_strbuf.h"
#include <assert.h>
#include <string.h>
int main(void) {
    TzStrBuf b;
    tz_strbuf_init(&b, 8u);
    assert(tz_strbuf_append_cstr(&b, "ab"));
    assert(tz_strbuf_append_char(&b, 'c'));
    assert(tz_strbuf_append(&b, "", 0u));
    assert(strcmp(tz_strbuf_data(&b), "abc") == 0);
    assert(tz_strbuf_append(&b, "12345", 5u));
    assert(b.len == 8u);
    assert(!tz_strbuf_append_char(&b, 'x'));
    assert(b.err);
    tz_strbuf_clear(&b);
    assert(b.len == 0u && !b.err);
    assert(tz_strbuf_append_cstr(&b, "ok"));
    assert(strcmp(tz_strbuf_data(&b), "ok") == 0);
    tz_strbuf_free(&b);
    assert(tz_strbuf_data(&b)[0] == '\0');
    return 0;
}
