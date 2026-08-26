#include "../unity/unity.h"
#include "../../include/hst.h"
#include "../../src/ordered_index.h"

void setUp(void) {}
void tearDown(void) {}

void test_ordered_index_sorting(void) {
    hst_table_t *table = NULL;
    hst_create(NULL, &table);
    TEST_ASSERT_NOT_NULL(table);

    /* Insert identifiers in unsorted order */
    const char *names[] = {"zebra", "apple", "mango", "banana", "cherry", "orange"};
    for (int i = 0; i < 6; ++i) {
        hst_symid_t sid = 0;
        hst_intern(table, names[i], 0, &sid);
        hst_symbol_attrs_t attrs = {0, 0, HST_FLAG_NS_ORDINARY, 1, 1};
        hst_handle_t h = 0;
        hst_insert(table, sid, &attrs, &h);
    }

    hst_handle_t *handles = NULL;
    size_t count = 0;
    hst_status_t st = hst_ordered_symbols(table, 0, &handles, &count);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_EQUAL_UINT(6, count);
    TEST_ASSERT_NOT_NULL(handles);

    /* Check that output is sorted alphabetically: apple, banana, cherry, mango, orange, zebra */
    const char *expected[] = {"apple", "banana", "cherry", "mango", "orange", "zebra"};
    for (size_t i = 0; i < count; ++i) {
        const hst_symbol_record_t *rec = hst_get_record(table, handles[i]);
        TEST_ASSERT_NOT_NULL(rec);
        hst_string_view_t s = hst_get_string(table, rec->sym_id);
        TEST_ASSERT_EQUAL_STRING(expected[i], s.data);
    }

    hst_destroy(table);
}

int main(void) {
    UnityBegin("test_ordered_index.c");
    RUN_TEST(test_ordered_index_sorting);
    return UnityEnd();
}
