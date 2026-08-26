#ifndef COMPILER_SEMANTIC_H
#define COMPILER_SEMANTIC_H

#include "parser.h"
#include "../include/hst.h"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    DIAG_ERROR,
    DIAG_WARNING
} diag_severity_t;

typedef struct diag_msg {
    diag_severity_t severity;
    uint32_t line;
    uint32_t col;
    char message[256];
    struct diag_msg *next;
} diag_msg_t;

typedef struct {
    hst_table_t *table;
    hst_pool_t *pool;
    diag_msg_t *diagnostics;
    uint32_t error_count;
    uint32_t warning_count;
    uint32_t current_frame_offset;
} semantic_analyser_t;

void semantic_analyser_init(semantic_analyser_t *sa, hst_table_t *table, hst_pool_t *pool);
bool semantic_analyse(semantic_analyser_t *sa, ast_node_t *ast);
void semantic_print_diagnostics(const semantic_analyser_t *sa, FILE *stream);

#ifdef __cplusplus
}
#endif

#endif /* COMPILER_SEMANTIC_H */
