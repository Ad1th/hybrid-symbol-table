#include "../unity/unity.h"
#include "../../include/hst_arena.h"
#include <stdint.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

void test_arena_basic_alloc(void) {
    hst_pool_t *pool = hst_pool_create(1024);
    TEST_ASSERT_NOT_NULL(pool);

    void *p1 = hst_pool_alloc(pool, 64, 8);
    TEST_ASSERT_NOT_NULL(p1);
    TEST_ASSERT_EQUAL_UINT(0, (uintptr_t)p1 % 8);

    void *p2 = hst_pool_alloc(pool, 128, 16);
    TEST_ASSERT_NOT_NULL(p2);
    TEST_ASSERT_EQUAL_UINT(0, (uintptr_t)p2 % 16);

    TEST_ASSERT(hst_pool_total_allocated(pool) >= 192);

    hst_pool_destroy(pool);
}

void test_arena_mark_rewind(void) {
    hst_pool_t *pool = hst_pool_create(1024);

    void *p1 = hst_pool_alloc(pool, 100, 8);
    TEST_ASSERT_NOT_NULL(p1);
    memset(p1, 0xAA, 100);

    hst_pool_mark_t mark = hst_pool_mark(pool);
    size_t alloc_at_mark = hst_pool_total_allocated(pool);

    void *p2 = hst_pool_alloc(pool, 200, 8);
    TEST_ASSERT_NOT_NULL(p2);
    TEST_ASSERT(hst_pool_total_allocated(pool) > alloc_at_mark);

    /* Rewind to mark */
    hst_pool_rewind(pool, mark);
    TEST_ASSERT_EQUAL_UINT(alloc_at_mark, hst_pool_total_allocated(pool));

    /* Next allocation should reuse the space after mark */
    void *p3 = hst_pool_alloc(pool, 200, 8);
    TEST_ASSERT_EQUAL_PTR(p2, p3);

    hst_pool_destroy(pool);
}

void test_arena_multi_chunk_growth(void) {
    hst_pool_t *pool = hst_pool_create(256);

    /* Allocate more than 256 bytes across multiple chunks */
    for (int i = 0; i < 20; ++i) {
        void *p = hst_pool_alloc(pool, 64, 8);
        TEST_ASSERT_NOT_NULL(p);
    }

    TEST_ASSERT(hst_pool_chunk_count(pool) > 1);
    TEST_ASSERT(hst_pool_peak_allocated(pool) >= 20 * 64);

    hst_pool_destroy(pool);
}

int main(void) {
    UnityBegin("test_arena.c");
    RUN_TEST(test_arena_basic_alloc);
    RUN_TEST(test_arena_mark_rewind);
    RUN_TEST(test_arena_multi_chunk_growth);
    return UnityEnd();
}
