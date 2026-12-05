#include "tz_hashmap.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    TzHashMap map;
    int values[100];
    char key[24];
    void *old = NULL;
    size_t i;
    tz_hashmap_init(&map, 100u);
    for (i = 0u; i < 100u; ++i) {
        values[i] = (int)i;
        (void)snprintf(key, sizeof key, "class-%zu", i);
        assert(tz_hashmap_put(&map, key, &values[i], NULL));
    }
    assert(map.len == 100u);
    for (i = 0u; i < 100u; ++i) {
        (void)snprintf(key, sizeof key, "class-%zu", i);
        assert(tz_hashmap_contains(&map, key));
        assert(tz_hashmap_get(&map, key) == &values[i]);
    }
    assert(!tz_hashmap_contains(&map, "missing"));
    assert(tz_hashmap_get(&map, "missing") == NULL);
    assert(tz_hashmap_put(&map, "class-42", &values[7], &old));
    assert(old == &values[42]);
    assert(tz_hashmap_get(&map, "class-42") == &values[7]);
    assert(!tz_hashmap_put(&map, "overflow", NULL, NULL));
    tz_hashmap_free(&map);
    assert(map.entries == NULL && map.len == 0u);
    tz_hashmap_init(&map, 0u);
    assert(!tz_hashmap_put(&map, "x", NULL, NULL));
    tz_hashmap_free(&map);
    return 0;
}
