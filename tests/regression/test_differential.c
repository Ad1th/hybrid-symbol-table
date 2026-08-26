#include "../unity/unity.h"
#include "../../include/hst.h"
#include "../../baselines/linear/linear_table.h"
#include "../../baselines/avl/avl_table.h"
#include "../../baselines/chained_hash/chained_hash_table.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

/* Simple LCG for deterministic reproducibility */
static uint32_t rng_state = 123456789;
static uint32_t rand_u32(void) {
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state;
}

void test_differential_fuzz(void) {
    hst_table_t *hybrid = NULL;
    linear_table_t *linear = NULL;
    avl_table_t *avl = NULL;
    chained_hash_table_t *chained = NULL;

    TEST_ASSERT_EQUAL_INT(HST_OK, hst_create(NULL, &hybrid));
    TEST_ASSERT_EQUAL_INT(BL_OK, linear_table_create(&linear));
    TEST_ASSERT_EQUAL_INT(BL_OK, avl_table_create(&avl));
    TEST_ASSERT_EQUAL_INT(BL_OK, chained_hash_table_create(&chained));

    const int POOL_SIZE = 100;
    char names[100][16];
    for (int i = 0; i < POOL_SIZE; ++i) {
        snprintf(names[i], sizeof(names[i]), "var_%03d", i);
    }

    int current_depth = 0;
    const int NUM_OPS = 10000;

    for (int op = 0; op < NUM_OPS; ++op) {
        uint32_t r = rand_u32() % 100;

        if (r < 15 && current_depth < 12) {
            /* ENTER SCOPE */
            hst_scope_id_t sid_h = 0;
            uint32_t sid_l = 0, sid_a = 0, sid_c = 0;
            TEST_ASSERT_EQUAL_INT(HST_OK, hst_enter_scope(hybrid, &sid_h));
            TEST_ASSERT_EQUAL_INT(BL_OK, linear_table_enter_scope(linear, &sid_l));
            TEST_ASSERT_EQUAL_INT(BL_OK, avl_table_enter_scope(avl, &sid_a));
            TEST_ASSERT_EQUAL_INT(BL_OK, chained_hash_table_enter_scope(chained, &sid_c));
            current_depth++;
        } else if (r < 30 && current_depth > 0) {
            /* EXIT SCOPE */
            TEST_ASSERT_EQUAL_INT(HST_OK, hst_exit_scope(hybrid));
            TEST_ASSERT_EQUAL_INT(BL_OK, linear_table_exit_scope(linear));
            TEST_ASSERT_EQUAL_INT(BL_OK, avl_table_exit_scope(avl));
            TEST_ASSERT_EQUAL_INT(BL_OK, chained_hash_table_exit_scope(chained));
            current_depth--;
        } else if (r < 65) {
            /* INSERT */
            int name_idx = rand_u32() % POOL_SIZE;
            const char *name = names[name_idx];

            hst_symid_t sym_id = 0;
            hst_intern(hybrid, name, 0, &sym_id);

            hst_symbol_attrs_t h_attrs = {HST_TYPE_ID_INT, (uint32_t)(op * 4), HST_FLAG_NS_ORDINARY, 1, 1};
            baseline_attrs_t b_attrs = {HST_TYPE_ID_INT, (uint32_t)(op * 4), 0x0001, 1, 1};

            hst_handle_t h_h = 0;
            uint32_t h_l = 0, h_a = 0, h_c = 0;

            hst_status_t st_h = hst_insert(hybrid, sym_id, &h_attrs, &h_h);
            baseline_status_t st_l = linear_table_insert(linear, name, &b_attrs, &h_l);
            baseline_status_t st_a = avl_table_insert(avl, name, &b_attrs, &h_a);
            baseline_status_t st_c = chained_hash_table_insert(chained, name, &b_attrs, &h_c);

            /* Both must succeed or both must detect duplicate in same scope */
            bool ok_h = (st_h == HST_OK);
            bool ok_l = (st_l == BL_OK);
            bool ok_a = (st_a == BL_OK);
            bool ok_c = (st_c == BL_OK);

            TEST_ASSERT_EQUAL_INT(ok_h, ok_l);
            TEST_ASSERT_EQUAL_INT(ok_h, ok_a);
            TEST_ASSERT_EQUAL_INT(ok_h, ok_c);
        } else {
            /* LOOKUP */
            int name_idx = rand_u32() % POOL_SIZE;
            const char *name = names[name_idx];

            hst_symid_t sym_id = 0;
            hst_intern(hybrid, name, 0, &sym_id);

            hst_handle_t h_h = 0;
            uint32_t h_l = 0, h_a = 0, h_c = 0;

            hst_status_t st_h = hst_lookup(hybrid, sym_id, &h_h);
            baseline_status_t st_l = linear_table_lookup(linear, name, &h_l);
            baseline_status_t st_a = avl_table_lookup(avl, name, &h_a);
            baseline_status_t st_c = chained_hash_table_lookup(chained, name, &h_c);

            bool found_h = (st_h == HST_OK);
            bool found_l = (st_l == BL_OK);
            bool found_a = (st_a == BL_OK);
            bool found_c = (st_c == BL_OK);

            TEST_ASSERT_EQUAL_INT(found_h, found_l);
            TEST_ASSERT_EQUAL_INT(found_h, found_a);
            TEST_ASSERT_EQUAL_INT(found_h, found_c);

            if (found_h) {
                /* Verify resolved scope is identical across all implementations */
                const hst_symbol_record_t *rec_h = hst_get_record(hybrid, h_h);
                const baseline_record_t *rec_l = linear_table_get_record(linear, h_l);
                const baseline_record_t *rec_a = avl_table_get_record(avl, h_a);
                const baseline_record_t *rec_c = chained_hash_table_get_record(chained, h_c);

                TEST_ASSERT_EQUAL_UINT32(rec_h->scope_id, rec_l->scope_id);
                TEST_ASSERT_EQUAL_UINT32(rec_h->scope_id, rec_a->scope_id);
                TEST_ASSERT_EQUAL_UINT32(rec_h->scope_id, rec_c->scope_id);
            }
        }
    }

    hst_destroy(hybrid);
    linear_table_destroy(linear);
    avl_table_destroy(avl);
    chained_hash_table_destroy(chained);
}

int main(void) {
    UnityBegin("test_differential.c");
    RUN_TEST(test_differential_fuzz);
    return UnityEnd();
}
