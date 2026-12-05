#include "tz_limits.h"
#include "tz_diag.h"
#include <assert.h>
int main(void) {
    TzLimits limits = tz_limits_default();
    TzDiagnostics diag;
    assert(tz_limits_validate(&limits));
    assert(limits.max_file == 64u * 1024u * 1024u);
    assert(limits.max_total_alloc >= limits.max_file);
    assert(!tz_limit_exceeded(limits.max_methods, limits.max_methods));
    assert(tz_limit_exceeded(limits.max_methods + 1u, limits.max_methods));
    limits.max_total_alloc = 1u;
    assert(!tz_limits_validate(&limits));
    tz_diag_init(&diag, 3u);
    assert(tz_diag_add(&diag, TZ_DIAG_WARNING, TZ_W_UNKNOWN_ATTRIBUTE, 1, 0x20u, "unknown attribute"));
    assert(tz_diag_add(&diag, TZ_DIAG_ERROR, TZ_E_BOUNDS, 1, 0x30u, "truncated input"));
    assert(diag.len == 2u && diag.has_error);
    assert(diag.items[0].offset == 0x20u);
    assert(diag.items[0].severity == TZ_DIAG_WARNING);
    assert(tz_diag_code_name(TZ_E_BOUNDS)[0] == 'T');
    assert(tz_diag_add(&diag, TZ_DIAG_WARNING, TZ_W_RECOVERED, 0, 0u, "third"));
    assert(!tz_diag_add(&diag, TZ_DIAG_WARNING, TZ_W_RECOVERED, 0, 0u, "fourth"));
    assert(diag.err);
    tz_diag_free(&diag);
    assert(diag.len == 0u && !diag.err);
    return 0;
}
