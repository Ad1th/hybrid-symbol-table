#include "../unity/unity.h"
#include "../../include/hst_interner.h"
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

void test_interner_basic(void) {
    hst_pool_t *pool = hst_pool_create(4096);
    hst_interner_t *interner = hst_interner_create(pool, 16);
    TEST_ASSERT_NOT_NULL(interner);

    hst_symid_t id1 = 0, id2 = 0, id3 = 0, id4 = 0;
    hst_status_t st1 = hst_interner_intern(interner, "variable_x", 0, &id1);
    hst_status_t st2 = hst_interner_intern(interner, "variable_y", 0, &id2);
    hst_status_t st3 = hst_interner_intern(interner, "variable_x", 0, &id3);
    hst_status_t st4 = hst_interner_intern(interner, "compute_value", 0, &id4);

    TEST_ASSERT_EQUAL_INT(HST_OK, st1);
    TEST_ASSERT_EQUAL_INT(HST_OK, st2);
    TEST_ASSERT_EQUAL_INT(HST_OK, st3);
    TEST_ASSERT_EQUAL_INT(HST_OK, st4);

    /* Duplicate intern of "variable_x" must return identical ID */
    TEST_ASSERT_EQUAL_UINT32(id1, id3);
    TEST_ASSERT(id1 != id2);
    TEST_ASSERT(id1 != id4);

    /* Verify string retrieval */
    hst_string_view_t s1 = hst_interner_get(interner, id1);
    TEST_ASSERT_EQUAL_UINT(strlen("variable_x"), s1.length);
    TEST_ASSERT_EQUAL_STRING("variable_x", s1.data);

    hst_string_view_t s2 = hst_interner_get(interner, id2);
    TEST_ASSERT_EQUAL_STRING("variable_y", s2.data);

    TEST_ASSERT_EQUAL_UINT(3, hst_interner_count(interner));

    hst_pool_destroy(pool);
}

void test_interner_growth(void) {
    hst_pool_t *pool = hst_pool_create(8192);
    hst_interner_t *interner = hst_interner_create(pool, 16);

    /* Insert 100 distinct strings to trigger table growth */
    char buf[64];
    hst_symid_t ids[100];
    for (int i = 0; i < 100; ++i) {
        snprintf(buf, sizeof(buf), "ident_%04d", i);
        hst_status_t st = hst_interner_intern(interner, buf, 0, &ids[i]);
        TEST_ASSERT_EQUAL_INT(HST_OK, st);
    }

    TEST_ASSERT_EQUAL_UINT(100, hst_interner_count(interner));

    /* Verify all retrieved strings match */
    for (int i = 0; i < 100; ++i) {
        snprintf(buf, sizeof(buf), "ident_%04d", i);
        hst_string_view_t view = hst_interner_get(interner, ids[i]);
        TEST_ASSERT_EQUAL_STRING(buf, view.data);
    }

    hst_pool_destroy(pool);
}

int main(void) {
    UnityBegin("test_interner.c");
    RUN_TEST(test_interner_basic);
    RUN_TEST(test_interner_growth);
    return UnityEnd();
}
