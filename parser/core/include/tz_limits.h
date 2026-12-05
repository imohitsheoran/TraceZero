#ifndef TZ_LIMITS_H
#define TZ_LIMITS_H
#include <stddef.h>
typedef struct {
    size_t max_file;
    size_t max_cp_entries;
    size_t max_methods;
    size_t max_code_len;
    size_t max_attrs;
    size_t max_depth;
    size_t max_total_alloc;
} TzLimits;
TzLimits tz_limits_default(void);
int tz_limits_validate(const TzLimits *limits);
int tz_limit_exceeded(size_t value, size_t maximum);
#endif
