#include "tz_errors.h"
const char *tz_diag_code_name(TzDiagCode code) {
    switch (code) {
        case TZ_E_NONE: return "TZ_E_NONE";
        case TZ_E_BOUNDS: return "TZ_E_BOUNDS";
        case TZ_E_OVERFLOW: return "TZ_E_OVERFLOW";
        case TZ_E_LIMIT: return "TZ_E_LIMIT";
        case TZ_E_OOM: return "TZ_E_OOM";
        case TZ_E_FORMAT: return "TZ_E_FORMAT";
        case TZ_E_UNSUPPORTED: return "TZ_E_UNSUPPORTED";
        case TZ_E_INTEGRITY: return "TZ_E_INTEGRITY";
        case TZ_W_UNKNOWN_ATTRIBUTE: return "TZ_W_UNKNOWN_ATTRIBUTE";
        case TZ_W_RECOVERED: return "TZ_W_RECOVERED";
        default: return "TZ_E_UNKNOWN";
    }
}
