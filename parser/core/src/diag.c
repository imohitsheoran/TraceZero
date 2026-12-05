#include "tz_diag.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
void tz_diag_init(TzDiagnostics *d, size_t max_items) {
    if (d == NULL) return;
    d->items = NULL; d->len = 0u; d->cap = 0u; d->max_items = max_items; d->has_error = 0; d->err = 0;
}
int tz_diag_add(TzDiagnostics *d, TzDiagSeverity severity, TzDiagCode code,
                int has_offset, uint64_t offset, const char *message) {
    size_t n, next;
    char *copy;
    TzDiagnostic *items;
    if (d == NULL || d->err || message == NULL ||
        (severity != TZ_DIAG_WARNING && severity != TZ_DIAG_ERROR)) return 0;
    if (d->len >= d->max_items) { d->err = 1; return 0; }
    n = strlen(message);
    if (n == SIZE_MAX) { d->err = 1; return 0; }
    copy = (char *)malloc(n + 1u);
    if (copy == NULL) { d->err = 1; return 0; }
    memcpy(copy, message, n + 1u);
    if (d->len == d->cap) {
        next = d->cap == 0u ? (d->max_items < 8u ? d->max_items : 8u) :
               (d->cap > SIZE_MAX / 2u ? d->max_items : d->cap * 2u);
        if (next > d->max_items) next = d->max_items;
        if (next <= d->cap || next > SIZE_MAX / sizeof(TzDiagnostic)) {
            free(copy); d->err = 1; return 0;
        }
        items = (TzDiagnostic *)realloc(d->items, next * sizeof(TzDiagnostic));
        if (items == NULL) { free(copy); d->err = 1; return 0; }
        d->items = items; d->cap = next;
    }
    d->items[d->len].severity = severity;
    d->items[d->len].code = code;
    d->items[d->len].offset = offset;
    d->items[d->len].has_offset = has_offset != 0;
    d->items[d->len].message = copy;
    d->len++;
    if (severity == TZ_DIAG_ERROR) d->has_error = 1;
    return 1;
}
void tz_diag_free(TzDiagnostics *d) {
    size_t i;
    if (d == NULL) return;
    for (i = 0u; i < d->len; ++i) free(d->items[i].message);
    free(d->items);
    d->items = NULL; d->len = 0u; d->cap = 0u; d->has_error = 0; d->err = 0;
}
