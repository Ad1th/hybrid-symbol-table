#include "../unity/unity.h"
#include "../../include/hst.h"

void setUp(void) {}
void tearDown(void) {}

void test_full_lifecycle_and_shadowing(void) {
    hst_table_t *table = NULL;
    hst_status_t st = hst_create(NULL, &table);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_NOT_NULL(table);
    TEST_ASSERT_EQUAL_UINT(1, hst_scope_count(table));

    /* Global scope: int x = 10; int g = 20; */
    hst_symid_t sym_x = 0, sym_g = 0, sym_loc = 0;
    hst_intern(table, "x", 0, &sym_x);
    hst_intern(table, "g", 0, &sym_g);
    hst_intern(table, "loc", 0, &sym_loc);

    hst_symbol_attrs_t attrs = {HST_TYPE_ID_INT, 0, HST_FLAG_NS_ORDINARY, 1, 1};
    hst_handle_t h_gx = 0, h_gg = 0;
    st = hst_insert(table, sym_x, &attrs, &h_gx);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    st = hst_insert(table, sym_g, &attrs, &h_gg);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);

    /* Duplicate in global scope must fail */
    hst_handle_t dummy = 0;
    st = hst_insert(table, sym_x, &attrs, &dummy);
    TEST_ASSERT_EQUAL_INT(HST_REDECLARED, st);

    /* Enter function scope */
    hst_scope_id_t sid_func = 0;
    st = hst_enter_scope(table, &sid_func);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_EQUAL_UINT(2, hst_scope_count(table));

    /* Local x in function scope shadows global x */
    hst_handle_t h_fx = 0, h_floc = 0;
    attrs.offset = 4;
    st = hst_insert(table, sym_x, &attrs, &h_fx);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT(h_fx != h_gx);

    attrs.offset = 8;
    st = hst_insert(table, sym_loc, &attrs, &h_floc);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);

    /* Lookup 'x' must resolve to function x (shadowing) */
    hst_handle_t res_x = 0;
    st = hst_lookup(table, sym_x, &res_x);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_EQUAL_UINT32(h_fx, res_x);

    /* Lookup 'g' must resolve to global g */
    hst_handle_t res_g = 0;
    st = hst_lookup(table, sym_g, &res_g);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_EQUAL_UINT32(h_gg, res_g);

    /* Enter inner block scope */
    hst_scope_id_t sid_block = 0;
    st = hst_enter_scope(table, &sid_block);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_EQUAL_UINT(3, hst_scope_count(table));

    /* Inner block x shadows function x */
    hst_handle_t h_bx = 0;
    attrs.offset = 12;
    st = hst_insert(table, sym_x, &attrs, &h_bx);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);

    st = hst_lookup(table, sym_x, &res_x);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_EQUAL_UINT32(h_bx, res_x);

    /* Exit inner block scope */
    st = hst_exit_scope(table);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_EQUAL_UINT(2, hst_scope_count(table));

    /* Lookup 'x' must now resolve to function x */
    st = hst_lookup(table, sym_x, &res_x);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_EQUAL_UINT32(h_fx, res_x);

    /* Exit function scope */
    st = hst_exit_scope(table);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_EQUAL_UINT(1, hst_scope_count(table));

    /* Lookup 'x' must now resolve to global x */
    st = hst_lookup(table, sym_x, &res_x);
    TEST_ASSERT_EQUAL_INT(HST_OK, st);
    TEST_ASSERT_EQUAL_UINT32(h_gx, res_x);

    /* Lookup 'loc' must now be NOT_FOUND */
    hst_handle_t res_loc = 0;
    st = hst_lookup(table, sym_loc, &res_loc);
    TEST_ASSERT_EQUAL_INT(HST_NOT_FOUND, st);

    hst_destroy(table);
}

int main(void) {
    UnityBegin("test_integration.c");
    RUN_TEST(test_full_lifecycle_and_shadowing);
    return UnityEnd();
}
