#include "../unity/unity.h"
#include "../../include/hst_hash.h"

void setUp(void) {}
void tearDown(void) {}

void test_hash_mixing(void) {
    uint32_t h1 = hst_hash_mix(1, 0);
    uint32_t h2 = hst_hash_mix(1, 0);
    TEST_ASSERT_EQUAL_UINT32(h1, h2);

    /* Different scope should produce different mixed hash */
    uint32_t h3 = hst_hash_mix(1, 1);
    TEST_ASSERT(h1 != h3);

    /* Different sym_id should produce different mixed hash */
    uint32_t h4 = hst_hash_mix(2, 0);
    TEST_ASSERT(h1 != h4);
}

void test_hash_string(void) {
    uint32_t h1 = hst_hash_string("variable_x", 10);
    uint32_t h2 = hst_hash_string("variable_x", 10);
    TEST_ASSERT_EQUAL_UINT32(h1, h2);

    uint32_t h3 = hst_hash_string("variable_y", 10);
    TEST_ASSERT(h1 != h3);
}

int main(void) {
    UnityBegin("test_hash.c");
    RUN_TEST(test_hash_mixing);
    RUN_TEST(test_hash_string);
    return UnityEnd();
}
