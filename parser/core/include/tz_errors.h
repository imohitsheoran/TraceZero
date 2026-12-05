#ifndef TZ_ERRORS_H
#define TZ_ERRORS_H
typedef enum {
    TZ_E_NONE = 0,
    TZ_E_BOUNDS,
    TZ_E_OVERFLOW,
    TZ_E_LIMIT,
    TZ_E_OOM,
    TZ_E_FORMAT,
    TZ_E_UNSUPPORTED,
    TZ_E_INTEGRITY,
    TZ_W_UNKNOWN_ATTRIBUTE,
    TZ_W_RECOVERED
} TzDiagCode;
const char *tz_diag_code_name(TzDiagCode code);
#endif
