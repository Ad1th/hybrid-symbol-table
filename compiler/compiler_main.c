#include "lexer.h"
#include "parser.h"
#include "semantic.h"
#include "ir.h"
#include "../include/hst.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "Error: Cannot open file '%s'\n", path);
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0) {
        fclose(f);
        return NULL;
    }
    char *buf = (char *)malloc(sz + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t read_bytes = fread(buf, 1, sz, f);
    buf[read_bytes] = '\0';
    fclose(f);
    if (out_len) *out_len = read_bytes;
    return buf;
}

static void print_banner(void) {
    printf("=================================================================\n");
    printf("   HYBRID SYMBOL TABLE FOR EMBEDDED COMPILERS - DEMO (REVIEW-2)  \n");
    printf("   Cache-Conscious Per-Scope Adaptive Architecture (C11)        \n");
    printf("=================================================================\n\n");
}

int main(int argc, char **argv) {
    print_banner();

    if (argc < 2) {
        printf("Usage:\n");
        printf("  %s <source_file.c>              Run compilation pipeline & diagnostics\n", argv[0]);
        printf("  %s --dump <source_file.c>       Run pipeline and dump symbol table\n", argv[0]);
        printf("  %s --stats <source_file.c>      Run pipeline and show operational metrics\n", argv[0]);
        printf("  %s --dot <source_file.c>        Run pipeline and output Graphviz DOT\n", argv[0]);
        printf("  %s --ir <source_file.c>         Run pipeline and output TAC IR\n", argv[0]);
        return 1;
    }

    bool opt_dump = false;
    bool opt_stats = false;
    bool opt_dot = false;
    bool opt_ir = true;
    const char *filepath = NULL;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--dump") == 0) {
            opt_dump = true;
        } else if (strcmp(argv[i], "--stats") == 0) {
            opt_stats = true;
        } else if (strcmp(argv[i], "--dot") == 0) {
            opt_dot = true;
        } else if (strcmp(argv[i], "--ir") == 0) {
            opt_ir = true;
        } else if (argv[i][0] != '-') {
            filepath = argv[i];
        }
    }

    if (!filepath) {
        fprintf(stderr, "Error: No input file specified.\n");
        return 1;
    }

    size_t src_len = 0;
    char *source = read_file(filepath, &src_len);
    if (!source) return 1;

    printf("[1/5] LEXICAL ANALYSIS & STRING INTERNING\n");
    hst_table_t *table = NULL;
    hst_config_t cfg = {0, 0, 0, 0};
    hst_status_t st = hst_create(&cfg, &table);
    if (st != HST_OK) {
        fprintf(stderr, "Failed to initialize hybrid symbol table (error %d)\n", st);
        free(source);
        return 1;
    }

    hst_pool_t *ast_pool = hst_pool_create(64 * 1024);

    printf("[2/5] SYNTAX ANALYSIS (RECURSIVE-DESCENT PARSING)\n");
    parser_t parser;
    parser_init(&parser, source, src_len, table, ast_pool);
    ast_node_t *ast = parser_parse_program(&parser);

    if (parser.has_error) {
        fprintf(stderr, "%s\n", parser.error_msg);
    } else {
        printf("      Parsed AST successfully.\n");
    }

    printf("[3/5] SYMBOL TABLE POPULATION & SEMANTIC ANALYSIS\n");
    semantic_analyser_t sa;
    semantic_analyser_init(&sa, table, ast_pool);
    bool sem_ok = semantic_analyse(&sa, ast);

    if (!sem_ok) {
        printf("      Semantic analysis encountered %u error(s) and %u warning(s):\n",
               sa.error_count, sa.warning_count);
        semantic_print_diagnostics(&sa, stderr);
    } else {
        printf("      Semantic analysis PASSED with 0 errors (%u warnings).\n", sa.warning_count);
        if (sa.warning_count > 0) {
            semantic_print_diagnostics(&sa, stdout);
        }
    }

    printf("[4/5] INTERMEDIATE REPRESENTATION GENERATION (TAC)\n");
    ir_program_t *ir = ir_generate(ast, table, ast_pool);
    if (ir && opt_ir) {
        ir_print(ir, table, stdout);
    }

    printf("[5/5] POST-PROCESSING & INTROSPECTION\n");
    if (opt_dump) {
        hst_dump(table, stdout);
    }
    if (opt_dot) {
        hst_dump_dot(table, stdout);
    }
    if (opt_stats || (!opt_dump && !opt_dot)) {
        hst_metrics_t metrics;
        hst_get_metrics(table, &metrics);
        hst_metrics_dump(&metrics, stdout);
    }

    /* Cleanup */
    hst_destroy(table);
    hst_pool_destroy(ast_pool);
    free(source);

    printf("Done.\n");
    return sem_ok ? 0 : 1;
}
