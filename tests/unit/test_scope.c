#include "../unity/unity.h"
#include "../../include/hst_scope.h"
#include "../../src/scope.h"

void setUp(void) {}
void tearDown(void) {}

void test_scope_tier_a_and_promotion(void) {
    hst_pool_t *pool = hst_pool_create(4096);
    hst_pool_mark_t mark = hst_pool_mark(pool);
    hst_scope_frame_t *frame = hst_scope_create(pool, 1, 0, mark);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_INT(HST_TIER_A, frame->tier);
    TEST_ASSERT_EQUAL_UINT(0, frame->count);

    /* Insert 8 symbols in Tier A */
    for (uint32_t i = 1; i <= 8; ++i) {
        bool promoted = false, rehashed = false;
        hst_status_t st = hst_scope_insert_entry(frame, pool, i, 100 + i, &promoted, &rehashed);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
        TEST_ASSERT_FALSE(promoted);
        TEST_ASSERT_EQUAL_INT(HST_TIER_A, frame->tier);
    }
    TEST_ASSERT_EQUAL_UINT(8, frame->count);

    /* Verify all 8 can be probed in Tier A */
    for (uint32_t i = 1; i <= 8; ++i) {
        uint32_t handle = 0, probes = 0;
        hst_status_t st = hst_scope_probe(frame, i, &handle, &probes);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
        TEST_ASSERT_EQUAL_UINT32(100 + i, handle);
        TEST_ASSERT(probes <= 8);
    }

    /* 9th insertion must promote to Tier B */
    bool promoted = false, rehashed = false;
    hst_status_t st9 = hst_scope_insert_entry(frame, pool, 9, 109, &promoted, &rehashed);
    TEST_ASSERT_EQUAL_INT(HST_OK, st9);
    TEST_ASSERT_TRUE(promoted);
    TEST_ASSERT_EQUAL_INT(HST_TIER_B, frame->tier);
    TEST_ASSERT_EQUAL_UINT(9, frame->count);

    /* Verify all 9 can be probed in Tier B */
    for (uint32_t i = 1; i <= 9; ++i) {
        uint32_t handle = 0, probes = 0;
        hst_status_t st = hst_scope_probe(frame, i, &handle, &probes);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
        TEST_ASSERT_EQUAL_UINT32(100 + i, handle);
    }

    /* Insert up to 50 entries to test Tier B rehashing */
    for (uint32_t i = 10; i <= 50; ++i) {
        hst_scope_insert_entry(frame, pool, i, 100 + i, &promoted, &rehashed);
    }
    TEST_ASSERT_EQUAL_UINT(50, frame->count);

    /* Verify all 50 entries exist */
    for (uint32_t i = 1; i <= 50; ++i) {
        uint32_t handle = 0, probes = 0;
        hst_status_t st = hst_scope_probe(frame, i, &handle, &probes);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
        TEST_ASSERT_EQUAL_UINT32(100 + i, handle);
    }

    hst_pool_destroy(pool);
}

int main(void) {
    UnityBegin("test_scope.c");
    RUN_TEST(test_scope_tier_a_and_promotion);
    return UnityEnd();
}
