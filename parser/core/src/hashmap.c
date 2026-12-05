#include "tz_hashmap.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static uint64_t hash_key(const char *key, size_t len) {
    uint64_t h = UINT64_C(14695981039346656037);
    size_t i;
    for (i = 0u; i < len; ++i) { h ^= (uint8_t)key[i]; h *= UINT64_C(1099511628211); }
    return h == 0u ? 1u : h;
}
static size_t find_slot(const TzHashMap *map, const char *key, size_t len, uint64_t hash, int *found) {
    size_t slot = (size_t)(hash & (uint64_t)(map->cap - 1u));
    size_t probes;
    for (probes = 0u; probes < map->cap; ++probes) {
        const TzHashEntry *e = &map->entries[slot];
        if (!e->occupied) { *found = 0; return slot; }
        if (e->hash == hash && e->key_len == len && memcmp(e->key, key, len) == 0) { *found = 1; return slot; }
        slot = (slot + 1u) & (map->cap - 1u);
    }
    *found = 0;
    return map->cap;
}
static int grow(TzHashMap *map) {
    size_t next = map->cap == 0u ? 8u : map->cap * 2u;
    TzHashEntry *old = map->entries;
    size_t old_cap = map->cap, i;
    if (map->cap > SIZE_MAX / 2u || next > SIZE_MAX / sizeof(TzHashEntry)) { map->err = 1; return 0; }
    map->entries = (TzHashEntry *)calloc(next, sizeof(TzHashEntry));
    if (map->entries == NULL) { map->entries = old; map->err = 1; return 0; }
    map->cap = next;
    for (i = 0u; i < old_cap; ++i) {
        if (old[i].occupied) {
            int found = 0;
            size_t slot = find_slot(map, old[i].key, old[i].key_len, old[i].hash, &found);
            if (slot == map->cap) { free(map->entries); map->entries = old; map->cap = old_cap; map->err = 1; return 0; }
            map->entries[slot] = old[i];
        }
    }
    free(old);
    return 1;
}
void tz_hashmap_init(TzHashMap *map, size_t max_items) {
    if (map == NULL) return;
    map->entries = NULL; map->len = 0u; map->cap = 0u; map->max_items = max_items; map->err = 0;
}
int tz_hashmap_put(TzHashMap *map, const char *key, void *value, void **old_value) {
    size_t len, slot;
    uint64_t hash;
    int found = 0;
    char *copy;
    if (old_value != NULL) *old_value = NULL;
    if (map == NULL || map->err || key == NULL) return 0;
    len = strlen(key); hash = hash_key(key, len);
    if (map->cap != 0u) {
        slot = find_slot(map, key, len, hash, &found);
        if (found) { if (old_value != NULL) *old_value = map->entries[slot].value; map->entries[slot].value = value; return 1; }
    }
    if (map->len >= map->max_items) { map->err = 1; return 0; }
    if (map->cap == 0u || map->len + 1u > map->cap - map->cap / 3u) {
        if (!grow(map)) return 0;
    }
    slot = find_slot(map, key, len, hash, &found);
    if (slot == map->cap || found) { map->err = 1; return 0; }
    copy = (char *)malloc(len + 1u);
    if (copy == NULL) { map->err = 1; return 0; }
    memcpy(copy, key, len + 1u);
    map->entries[slot].key = copy; map->entries[slot].key_len = len;
    map->entries[slot].hash = hash; map->entries[slot].value = value;
    map->entries[slot].occupied = 1; map->len++;
    return 1;
}
void *tz_hashmap_get(const TzHashMap *map, const char *key) {
    size_t slot, len;
    int found = 0;
    if (map == NULL || map->entries == NULL || key == NULL || map->cap == 0u) return NULL;
    len = strlen(key);
    slot = find_slot(map, key, len, hash_key(key, len), &found);
    return found ? map->entries[slot].value : NULL;
}
int tz_hashmap_contains(const TzHashMap *map, const char *key) {
    size_t slot, len;
    int found = 0;
    if (map == NULL || map->entries == NULL || key == NULL || map->cap == 0u) return 0;
    len = strlen(key);
    slot = find_slot(map, key, len, hash_key(key, len), &found);
    (void)slot;
    return found;
}
void tz_hashmap_free(TzHashMap *map) {
    size_t i;
    if (map == NULL) return;
    for (i = 0u; i < map->cap; ++i) if (map->entries[i].occupied) free(map->entries[i].key);
    free(map->entries); map->entries = NULL; map->len = 0u; map->cap = 0u; map->err = 0;
}
