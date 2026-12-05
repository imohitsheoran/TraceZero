#ifndef TZ_HASHMAP_H
#define TZ_HASHMAP_H
#include <stddef.h>
#include <stdint.h>
typedef struct {
    char *key;
    size_t key_len;
    uint64_t hash;
    void *value;
    int occupied;
} TzHashEntry;
typedef struct {
    TzHashEntry *entries;
    size_t len, cap, max_items;
    int err;
} TzHashMap;
void tz_hashmap_init(TzHashMap *map, size_t max_items);
int tz_hashmap_put(TzHashMap *map, const char *key, void *value, void **old_value);
void *tz_hashmap_get(const TzHashMap *map, const char *key);
int tz_hashmap_contains(const TzHashMap *map, const char *key);
void tz_hashmap_free(TzHashMap *map);
#endif
