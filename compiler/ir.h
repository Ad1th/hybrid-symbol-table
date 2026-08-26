#ifndef COMPILER_IR_H
#define COMPILER_IR_H

#include "parser.h"
#include "../include/hst.h"
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    IR_OP_NONE = 0,
    IR_OP_LABEL,
    IR_OP_ASSIGN,
    IR_OP_ADD,
    IR_OP_SUB,
    IR_OP_MUL,
    IR_OP_DIV,
    IR_OP_CMP_EQ,
    IR_OP_CMP_NEQ,
    IR_OP_CMP_LT,
    IR_OP_CMP_LTE,
    IR_OP_CMP_GT,
    IR_OP_CMP_GTE,
    IR_OP_JUMP,
    IR_OP_JUMP_IF,
    IR_OP_PARAM,
    IR_OP_CALL,
    IR_OP_RETURN,
    IR_OP_LOAD,
    IR_OP_STORE
} ir_opcode_t;

typedef enum {
    OPERAND_NONE = 0,
    OPERAND_SYM,     /* references SymID & Handle */
    OPERAND_TEMP,    /* temporary index t0, t1... */
    OPERAND_CONST,   /* numeric constant */
    OPERAND_LABEL    /* label target index */
} ir_operand_kind_t;

typedef struct {
    ir_operand_kind_t kind;
    union {
        struct {
            hst_symid_t sym_id;
            hst_handle_t handle;
        } sym;
        uint32_t temp_id;
        int64_t const_val;
        uint32_t label_id;
    } data;
} ir_operand_t;

typedef struct ir_inst {
    ir_opcode_t op;
    ir_operand_t dest;
    ir_operand_t src1;
    ir_operand_t src2;
    struct ir_inst *next;
} ir_inst_t;

typedef struct {
    ir_inst_t *head;
    ir_inst_t *tail;
    uint32_t next_temp;
    uint32_t next_label;
    hst_pool_t *pool;
} ir_program_t;

ir_program_t *ir_generate(ast_node_t *ast, hst_table_t *table, hst_pool_t *pool);
void ir_print(const ir_program_t *prog, const hst_table_t *table, FILE *stream);

#ifdef __cplusplus
}
#endif

#endif /* COMPILER_IR_H */
