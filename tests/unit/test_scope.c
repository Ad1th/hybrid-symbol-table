#include "../unity/unity.h"
#include "../../include/hst_scope.h"
#include "../../src/scope.h"

void setUp(void) {}
void tearDown(void) {}

void test_scope_tier_a_and_promotion(void) {
    hst_pool_t *pool = hst_pool_create(64 * 1024);
    hst_pool_mark_t mark = hst_pool_mark(pool);
    hst_scope_frame_t *frame = hst_scope_create(pool, 1, 0, mark);
    TEST_ASSERT_NOT_NULL(frame);

    /* N = 0 */
    TEST_ASSERT_EQUAL_INT(HST_TIER_A, frame->tier);
    TEST_ASSERT_EQUAL_UINT(0, frame->count);
    uint32_t handle = 0, probes = 0;
    TEST_ASSERT_EQUAL_INT(HST_NOT_FOUND, hst_scope_probe(frame, 999, &handle, &probes));

    /* N = 1 */
    bool promoted = false, rehashed = false;
    hst_status_t st = hst_scope_insert_entry(frame, pool, 1, 101, &promoted, &rehashed);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_FALSE(promoted);
    TEST_ASSERT_EQUAL_INT(HST_TIER_A, frame->tier);
    TEST_ASSERT_EQUAL_UINT(1, frame->count);
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_scope_probe(frame, 1, &handle, &probes));
    TEST_ASSERT_EQUAL_UINT32(101, handle);

    /* Insert up to N = 8 (stay in Tier A) */
    for (uint32_t i = 2; i <= 8; ++i) {
        st = hst_scope_insert_entry(frame, pool, i, 100 + i, &promoted, &rehashed);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
        TEST_ASSERT_FALSE(promoted);
        TEST_ASSERT_EQUAL_INT(HST_TIER_A, frame->tier);
    }
    TEST_ASSERT_EQUAL_UINT(8, frame->count);

    /* Verify all 8 can be probed in Tier A */
    for (uint32_t i = 1; i <= 8; ++i) {
        st = hst_scope_probe(frame, i, &handle, &probes);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
        TEST_ASSERT_EQUAL_UINT32(100 + i, handle);
        TEST_ASSERT(probes <= 8);
    }

    /* N = 9: Exactly the 9th insertion MUST promote to Tier B */
    st = hst_scope_insert_entry(frame, pool, 9, 109, &promoted, &rehashed);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_TRUE(promoted);
    TEST_ASSERT_EQUAL_INT(HST_TIER_B, frame->tier);
    TEST_ASSERT_EQUAL_UINT(9, frame->count);

    /* Verify all 9 can be probed in Tier B */
    for (uint32_t i = 1; i <= 9; ++i) {
        st = hst_scope_probe(frame, i, &handle, &probes);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
        TEST_ASSERT_EQUAL_UINT32(100 + i, handle);
    }

    /* Test N = 16 */
    for (uint32_t i = 10; i <= 16; ++i) {
        st = hst_scope_insert_entry(frame, pool, i, 100 + i, &promoted, &rehashed);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
        TEST_ASSERT_FALSE(promoted); /* Already Tier B */
    }
    TEST_ASSERT_EQUAL_UINT(16, frame->count);
    for (uint32_t i = 1; i <= 16; ++i) {
        TEST_ASSERT_EQUAL_INT(HST_OK, hst_scope_probe(frame, i, &handle, &probes));
        TEST_ASSERT_EQUAL_UINT32(100 + i, handle);
    }

    /* Test N = 32 */
    for (uint32_t i = 17; i <= 32; ++i) {
        st = hst_scope_insert_entry(frame, pool, i, 100 + i, &promoted, &rehashed);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
    }
    TEST_ASSERT_EQUAL_UINT(32, frame->count);
    for (uint32_t i = 1; i <= 32; ++i) {
        TEST_ASSERT_EQUAL_INT(HST_OK, hst_scope_probe(frame, i, &handle, &probes));
        TEST_ASSERT_EQUAL_UINT32(100 + i, handle);
    }

    /* Test N = 100 */
    for (uint32_t i = 33; i <= 100; ++i) {
        st = hst_scope_insert_entry(frame, pool, i, 100 + i, &promoted, &rehashed);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
    }
    TEST_ASSERT_EQUAL_UINT(100, frame->count);
    for (uint32_t i = 1; i <= 100; ++i) {
        TEST_ASSERT_EQUAL_INT(HST_OK, hst_scope_probe(frame, i, &handle, &probes));
        TEST_ASSERT_EQUAL_UINT32(100 + i, handle);
    }

    /* Test N = 1000 */
    for (uint32_t i = 101; i <= 1000; ++i) {
        st = hst_scope_insert_entry(frame, pool, i, 100 + i, &promoted, &rehashed);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
    }
    TEST_ASSERT_EQUAL_UINT(1000, frame->count);
    for (uint32_t i = 1; i <= 1000; ++i) {
        TEST_ASSERT_EQUAL_INT(HST_OK, hst_scope_probe(frame, i, &handle, &probes));
        TEST_ASSERT_EQUAL_UINT32(100 + i, handle);
    }

    /* Test N = 10000 */
    for (uint32_t i = 1001; i <= 10000; ++i) {
        st = hst_scope_insert_entry(frame, pool, i, 100 + i, &promoted, &rehashed);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
    }
    TEST_ASSERT_EQUAL_UINT(10000, frame->count);
    for (uint32_t i = 1; i <= 10000; ++i) {
        TEST_ASSERT_EQUAL_INT(HST_OK, hst_scope_probe(frame, i, &handle, &probes));
        TEST_ASSERT_EQUAL_UINT32(100 + i, handle);
    }

    hst_pool_destroy(pool);
}

int main(void) {
    UnityBegin("test_scope.c");
    RUN_TEST(test_scope_tier_a_and_promotion);
    return UnityEnd();
}
