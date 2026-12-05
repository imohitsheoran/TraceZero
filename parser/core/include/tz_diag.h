#ifndef TZ_DIAG_H
#define TZ_DIAG_H
#include <stddef.h>
#include <stdint.h>
#include "tz_errors.h"
typedef enum { TZ_DIAG_WARNING = 1, TZ_DIAG_ERROR = 2 } TzDiagSeverity;
typedef struct {
    TzDiagSeverity severity;
    TzDiagCode code;
    uint64_t offset;
    int has_offset;
    char *message;
} TzDiagnostic;
typedef struct {
    TzDiagnostic *items;
    size_t len, cap, max_items;
    int has_error;
    int err;
} TzDiagnostics;
void tz_diag_init(TzDiagnostics *diag, size_t max_items);
int tz_diag_add(TzDiagnostics *diag, TzDiagSeverity severity, TzDiagCode code,
                int has_offset, uint64_t offset, const char *message);
void tz_diag_free(TzDiagnostics *diag);
#endif
