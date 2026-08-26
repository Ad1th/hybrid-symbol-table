#include "../unity/unity.h"
#include "../../include/hst.h"
#include <stdio.h>
#include <stdlib.h>

void setUp(void) {}
void tearDown(void) {}

void test_correctness_basic(void) {
    hst_table_t *table = NULL;
    hst_create(NULL, &table);

    hst_symid_t id_a = 0, id_b = 0, id_missing = 0;
    hst_intern(table, "alpha", 0, &id_a);
    hst_intern(table, "beta", 0, &id_b);
    hst_intern(table, "gamma", 0, &id_missing);

    hst_symbol_attrs_t attrs = {HST_TYPE_ID_INT, 0, HST_FLAG_NS_ORDINARY, 10, 5};
    hst_handle_t ha = 0, hb = 0;
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_insert(table, id_a, &attrs, &ha));
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_insert(table, id_b, &attrs, &hb));

    /* Duplicate insert in same scope must fail */
    hst_handle_t h_dup = 0;
    TEST_ASSERT_EQUAL_INT(HST_REDECLARED, hst_insert(table, id_a, &attrs, &h_dup));

    /* Missing symbol must return NOT_FOUND */
    hst_handle_t h_miss = 0;
    TEST_ASSERT_EQUAL_INT(HST_NOT_FOUND, hst_lookup(table, id_missing, &h_miss));

    /* Valid lookups */
    hst_handle_t h_res = 0;
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_lookup(table, id_a, &h_res));
    TEST_ASSERT_EQUAL_UINT32(ha, h_res);

    const hst_symbol_record_t *rec = hst_get_record(table, ha);
    TEST_ASSERT_NOT_NULL(rec);
    TEST_ASSERT_EQUAL_UINT32(id_a, rec->sym_id);
    TEST_ASSERT_EQUAL_UINT32(0, rec->scope_id);
    TEST_ASSERT_EQUAL_UINT(10, rec->src_line);
    TEST_ASSERT_EQUAL_UINT(5, rec->src_col);

    hst_destroy(table);
}

void test_correctness_deep_nesting(void) {
    hst_table_t *table = NULL;
    hst_create(NULL, &table);

    const int DEPTH = 32;
    hst_symid_t ids[32];
    char buf[32];

    for (int d = 0; d < DEPTH; ++d) {
        if (d > 0) {
            hst_scope_id_t sid = 0;
            TEST_ASSERT_EQUAL_INT(HST_OK, hst_enter_scope(table, &sid));
            TEST_ASSERT_EQUAL_UINT(d + 1, hst_scope_count(table));
        }
        snprintf(buf, sizeof(buf), "var_depth_%d", d);
        hst_intern(table, buf, 0, &ids[d]);
        hst_symbol_attrs_t attrs = {HST_TYPE_ID_INT, (uint32_t)(d * 4), HST_FLAG_NS_ORDINARY, (uint16_t)(d + 1), 1};
        hst_handle_t h = 0;
        TEST_ASSERT_EQUAL_INT(HST_OK, hst_insert(table, ids[d], &attrs, &h));
    }

    /* From innermost scope, all 32 variables should be visible */
    for (int d = 0; d < DEPTH; ++d) {
        hst_handle_t h = 0;
        TEST_ASSERT_EQUAL_INT(HST_OK, hst_lookup(table, ids[d], &h));
    }

    /* Pop scopes one by one and verify visibility */
    for (int d = DEPTH - 1; d > 0; --d) {
        TEST_ASSERT_EQUAL_INT(HST_OK, hst_exit_scope(table));
        /* Variable from popped scope should now be NOT_FOUND */
        hst_handle_t h = 0;
        TEST_ASSERT_EQUAL_INT(HST_NOT_FOUND, hst_lookup(table, ids[d], &h));
        /* Variables from enclosing scopes should still be found */
        for (int enc = 0; enc < d; ++enc) {
            TEST_ASSERT_EQUAL_INT(HST_OK, hst_lookup(table, ids[enc], &h));
        }
    }

    hst_destroy(table);
}

void test_correctness_large_tier_b_population(void) {
    hst_table_t *table = NULL;
    hst_create(NULL, &table);

    const int COUNT = 1000;
    hst_symid_t ids[1000];
    hst_handle_t handles[1000];
    char buf[32];

    for (int i = 0; i < COUNT; ++i) {
        snprintf(buf, sizeof(buf), "large_sym_%04d", i);
        hst_intern(table, buf, 0, &ids[i]);
        hst_symbol_attrs_t attrs = {HST_TYPE_ID_INT, (uint32_t)(i * 4), HST_FLAG_NS_ORDINARY, 1, 1};
        TEST_ASSERT_EQUAL_INT(HST_OK, hst_insert(table, ids[i], &attrs, &handles[i]));
    }

    TEST_ASSERT_EQUAL_UINT(COUNT, hst_symbol_count(table));

    /* Verify all lookups succeed */
    for (int i = 0; i < COUNT; ++i) {
        hst_handle_t h = 0;
        TEST_ASSERT_EQUAL_INT(HST_OK, hst_lookup(table, ids[i], &h));
        TEST_ASSERT_EQUAL_UINT32(handles[i], h);
    }

    /* Lazy ordered index test on large population */
    hst_handle_t *ordered_handles = NULL;
    size_t ordered_count = 0;
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_ordered_symbols(table, 0, &ordered_handles, &ordered_count));
    TEST_ASSERT_EQUAL_UINT(COUNT, ordered_count);

    /* Verify handles are indeed in sorted order */
    for (size_t i = 1; i < ordered_count; ++i) {
        const hst_symbol_record_t *r1 = hst_get_record(table, ordered_handles[i - 1]);
        const hst_symbol_record_t *r2 = hst_get_record(table, ordered_handles[i]);
        hst_string_view_t s1 = hst_get_string(table, r1->sym_id);
        hst_string_view_t s2 = hst_get_string(table, r2->sym_id);
        int cmp = strcmp(s1.data, s2.data);
        TEST_ASSERT(cmp < 0);
    }

    hst_destroy(table);
}

void test_correctness_rapid_scope_cycles(void) {
    hst_table_t *table = NULL;
    hst_create(NULL, &table);

    /* Rapidly enter and exit scopes 5000 times, inserting 10 symbols each time */
    char buf[32];
    for (int cycle = 0; cycle < 5000; ++cycle) {
        hst_scope_id_t sid = 0;
        hst_enter_scope(table, &sid);
        for (int i = 0; i < 10; ++i) {
            snprintf(buf, sizeof(buf), "sym_%d", i);
            hst_symid_t id = 0;
            hst_intern(table, buf, 0, &id);
            hst_symbol_attrs_t attrs = {HST_TYPE_ID_INT, 0, HST_FLAG_NS_ORDINARY, 1, 1};
            hst_handle_t h = 0;
            hst_insert(table, id, &attrs, &h);
        }
        hst_exit_scope(table);
    }

    TEST_ASSERT_EQUAL_UINT(1, hst_scope_count(table));
    TEST_ASSERT_EQUAL_UINT(0, hst_symbol_count(table));

    hst_destroy(table);
}

int main(void) {
    UnityBegin("test_correctness.c");
    RUN_TEST(test_correctness_basic);
    RUN_TEST(test_correctness_deep_nesting);
    RUN_TEST(test_correctness_large_tier_b_population);
    RUN_TEST(test_correctness_rapid_scope_cycles);
    return UnityEnd();
}
