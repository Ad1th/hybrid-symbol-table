#include "../unity/unity.h"
#include "../../src/cache.h"

void setUp(void) {}
void tearDown(void) {}

void test_cache_operations(void) {
    hst_cache_entry_t cache[HST_CACHE_SIZE];
    hst_cache_init(cache);

    /* Miss on empty cache */
    uint32_t scope = 0, handle = 0;
    TEST_ASSERT_FALSE(hst_cache_lookup(cache, 10, &scope, &handle));

    /* Insert and hit */
    hst_cache_insert(cache, 10, 1, 100);
    TEST_ASSERT_TRUE(hst_cache_lookup(cache, 10, &scope, &handle));
    TEST_ASSERT_EQUAL_UINT32(1, scope);
    TEST_ASSERT_EQUAL_UINT32(100, handle);

    /* Another entry */
    hst_cache_insert(cache, 74, 2, 200); /* 74 & 63 == 10, replaces slot */
    TEST_ASSERT_TRUE(hst_cache_lookup(cache, 74, &scope, &handle));
    TEST_ASSERT_EQUAL_UINT32(2, scope);
    TEST_ASSERT_EQUAL_UINT32(200, handle);
    TEST_ASSERT_FALSE(hst_cache_lookup(cache, 10, &scope, &handle));

    /* Invalidate scope 2 */
    uint32_t inv = hst_cache_invalidate_scope(cache, 2);
    TEST_ASSERT_EQUAL_UINT32(1, inv);
    TEST_ASSERT_FALSE(hst_cache_lookup(cache, 74, &scope, &handle));
}

int main(void) {
    UnityBegin("test_cache.c");
    RUN_TEST(test_cache_operations);
    return UnityEnd();
}
