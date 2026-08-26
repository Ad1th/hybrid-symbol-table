#include "../unity/unity.h"
#include "../../include/hst.h"

void setUp(void) {}
void tearDown(void) {}

void test_namespace_coexistence(void) {
    hst_table_t *table = NULL;
    hst_create(NULL, &table);

    hst_symid_t id_foo = 0;
    hst_intern(table, "foo", 0, &id_foo);

    /* 1. Ordinary variable 'foo' */
    hst_symbol_attrs_t attr_var = {HST_TYPE_ID_INT, 0, HST_FLAG_NS_ORDINARY | HST_FLAG_KIND_VAR, 1, 1};
    hst_handle_t h_var = 0;
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_insert(table, id_foo, &attr_var, &h_var));

    /* 2. Struct tag 'struct foo' (same text 'foo', distinct tag namespace) */
    hst_symbol_attrs_t attr_tag = {HST_TYPE_ID_STRUCT, 0, HST_FLAG_NS_TAG | HST_FLAG_KIND_TAG, 2, 1};
    hst_handle_t h_tag = 0;
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_insert(table, id_foo, &attr_tag, &h_tag));
    TEST_ASSERT(h_var != h_tag);

    /* 3. Struct member 'foo' (distinct member namespace) */
    hst_symbol_attrs_t attr_member = {HST_TYPE_ID_INT, 0, HST_FLAG_NS_MEMBER | HST_FLAG_KIND_MEMBER, 2, 8};
    hst_handle_t h_member = 0;
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_insert(table, id_foo, &attr_member, &h_member));
    TEST_ASSERT(h_member != h_var && h_member != h_tag);

    /* 4. Label 'foo:' (distinct label namespace) */
    hst_symbol_attrs_t attr_lbl = {0, 0, HST_FLAG_NS_LABEL | HST_FLAG_KIND_LABEL, 3, 1};
    hst_handle_t h_lbl = 0;
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_insert(table, id_foo, &attr_lbl, &h_lbl));
    TEST_ASSERT(h_lbl != h_var && h_lbl != h_tag && h_lbl != h_member);

    /* Duplicate insert within SAME namespace must fail */
    hst_handle_t h_dup = 0;
    TEST_ASSERT_EQUAL_INT(HST_REDECLARED, hst_insert(table, id_foo, &attr_var, &h_dup));
    TEST_ASSERT_EQUAL_INT(HST_REDECLARED, hst_insert(table, id_foo, &attr_tag, &h_dup));
    TEST_ASSERT_EQUAL_INT(HST_REDECLARED, hst_insert(table, id_foo, &attr_member, &h_dup));
    TEST_ASSERT_EQUAL_INT(HST_REDECLARED, hst_insert(table, id_foo, &attr_lbl, &h_dup));

    /* Lookup with namespace filters */
    hst_handle_t res_var = 0, res_tag = 0, res_member = 0, res_lbl = 0;
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_lookup_with_flags(table, id_foo, HST_FLAG_NS_ORDINARY, &res_var));
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_lookup_with_flags(table, id_foo, HST_FLAG_NS_TAG, &res_tag));
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_lookup_with_flags(table, id_foo, HST_FLAG_NS_MEMBER, &res_member));
    TEST_ASSERT_EQUAL_INT(HST_OK, hst_lookup_with_flags(table, id_foo, HST_FLAG_NS_LABEL, &res_lbl));

    TEST_ASSERT_EQUAL_UINT32(h_var, res_var);
    TEST_ASSERT_EQUAL_UINT32(h_tag, res_tag);
    TEST_ASSERT_EQUAL_UINT32(h_member, res_member);
    TEST_ASSERT_EQUAL_UINT32(h_lbl, res_lbl);

    hst_destroy(table);
}

int main(void) {
    UnityBegin("test_namespaces.c");
    RUN_TEST(test_namespace_coexistence);
    return UnityEnd();
}
