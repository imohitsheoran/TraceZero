#include "tz_limits.h"
TzLimits tz_limits_default(void) {
    TzLimits limits = {64u * 1024u * 1024u, 65535u, 10000u, 65535u,
                       65535u, 64u, 256u * 1024u * 1024u};
    return limits;
}
int tz_limits_validate(const TzLimits *l) {
    if (l == 0) return 0;
    if (l->max_file == 0u || l->max_cp_entries == 0u || l->max_methods == 0u ||
        l->max_code_len == 0u || l->max_attrs == 0u || l->max_depth == 0u ||
        l->max_total_alloc == 0u) return 0;
    if (l->max_total_alloc < l->max_file) return 0;
    return 1;
}
int tz_limit_exceeded(size_t value, size_t maximum) { return value > maximum; }
