#include "../unity/unity.h"
#include "../../compiler/lexer.h"
#include "../../compiler/parser.h"
#include "../../compiler/semantic.h"
#include "../../compiler/ir.h"
#include "../../include/hst.h"
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

void test_compiler_pipeline_success(void) {
    const char *source =
        "int global_val = 10;\n"
        "int test(int a) {\n"
        "    int b = a + 5;\n"
        "    return b;\n"
        "}\n";

    hst_pool_t *ast_pool = hst_pool_create(64 * 1024);
    hst_table_t *table = NULL;
    hst_create(NULL, &table);

    parser_t parser;
    parser_init(&parser, source, strlen(source), table, ast_pool);
    ast_node_t *ast = parser_parse_program(&parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_FALSE(parser.has_error);

    semantic_analyser_t sa;
    semantic_analyser_init(&sa, table, ast_pool);
    bool sem_ok = semantic_analyse(&sa, ast);
    TEST_ASSERT_TRUE(sem_ok);
    TEST_ASSERT_EQUAL_UINT(0, sa.error_count);

    ir_program_t *prog = ir_generate(ast, table, ast_pool);
    TEST_ASSERT_NOT_NULL(prog);
    TEST_ASSERT_NOT_NULL(prog->head);

    hst_destroy(table);
    hst_pool_destroy(ast_pool);
}

void test_compiler_undeclared_variable(void) {
    const char *source =
        "int test(void) {\n"
        "    return undeclared_var + 1;\n"
        "}\n";

    hst_pool_t *ast_pool = hst_pool_create(64 * 1024);
    hst_table_t *table = NULL;
    hst_create(NULL, &table);

    parser_t parser;
    parser_init(&parser, source, strlen(source), table, ast_pool);
    ast_node_t *ast = parser_parse_program(&parser);
    TEST_ASSERT_NOT_NULL(ast);

    semantic_analyser_t sa;
    semantic_analyser_init(&sa, table, ast_pool);
    bool sem_ok = semantic_analyse(&sa, ast);
    TEST_ASSERT_FALSE(sem_ok);
    TEST_ASSERT(sa.error_count >= 1);

    hst_destroy(table);
    hst_pool_destroy(ast_pool);
}

void test_compiler_redeclaration_error(void) {
    const char *source =
        "int x;\n"
        "int x;\n";

    hst_pool_t *ast_pool = hst_pool_create(64 * 1024);
    hst_table_t *table = NULL;
    hst_create(NULL, &table);

    parser_t parser;
    parser_init(&parser, source, strlen(source), table, ast_pool);
    ast_node_t *ast = parser_parse_program(&parser);
    TEST_ASSERT_NOT_NULL(ast);

    semantic_analyser_t sa;
    semantic_analyser_init(&sa, table, ast_pool);
    bool sem_ok = semantic_analyse(&sa, ast);
    TEST_ASSERT_FALSE(sem_ok);
    TEST_ASSERT(sa.error_count >= 1);

    hst_destroy(table);
    hst_pool_destroy(ast_pool);
}

int main(void) {
    UnityBegin("test_compiler.c");
    RUN_TEST(test_compiler_pipeline_success);
    RUN_TEST(test_compiler_undeclared_variable);
    RUN_TEST(test_compiler_redeclaration_error);
    return UnityEnd();
}
