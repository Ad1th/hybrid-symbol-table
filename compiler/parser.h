#ifndef COMPILER_PARSER_H
#define COMPILER_PARSER_H

#include "lexer.h"
#include "../include/hst.h"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AST_PROGRAM,
    AST_VAR_DECL,
    AST_STRUCT_DECL,
    AST_FUNC_DECL,
    AST_BLOCK,
    AST_IF,
    AST_WHILE,
    AST_FOR,
    AST_RETURN,
    AST_EXPR_STMT,
    AST_BINARY_EXPR,
    AST_UNARY_EXPR,
    AST_ASSIGN_EXPR,
    AST_IDENT_EXPR,
    AST_LITERAL_EXPR,
    AST_CALL_EXPR,
    AST_MEMBER_EXPR
} ast_kind_t;

typedef struct ast_node ast_node_t;

typedef struct ast_node_list {
    ast_node_t *node;
    struct ast_node_list *next;
} ast_node_list_t;

struct ast_node {
    ast_kind_t kind;
    uint32_t line;
    uint32_t col;

    union {
        /* AST_PROGRAM */
        struct {
            ast_node_list_t *declarations;
        } program;

        /* AST_VAR_DECL */
        struct {
            uint32_t type_id;
            hst_symid_t sym_id;
            uint16_t flags;
            ast_node_t *init_expr;
        } var_decl;

        /* AST_STRUCT_DECL */
        struct {
            hst_symid_t tag_sym_id;
            ast_node_list_t *members;
        } struct_decl;

        /* AST_FUNC_DECL */
        struct {
            uint32_t return_type_id;
            hst_symid_t sym_id;
            ast_node_list_t *params;
            ast_node_t *body; /* AST_BLOCK */
        } func_decl;

        /* AST_BLOCK */
        struct {
            ast_node_list_t *stmts;
            hst_scope_id_t scope_id;
        } block;

        /* AST_IF */
        struct {
            ast_node_t *cond;
            ast_node_t *then_branch;
            ast_node_t *else_branch;
        } if_stmt;

        /* AST_WHILE */
        struct {
            ast_node_t *cond;
            ast_node_t *body;
        } while_stmt;

        /* AST_FOR */
        struct {
            ast_node_t *init;
            ast_node_t *cond;
            ast_node_t *step;
            ast_node_t *body;
        } for_stmt;

        /* AST_RETURN */
        struct {
            ast_node_t *expr;
        } return_stmt;

        /* AST_EXPR_STMT */
        struct {
            ast_node_t *expr;
        } expr_stmt;

        /* AST_BINARY_EXPR */
        struct {
            token_kind_t op;
            ast_node_t *left;
            ast_node_t *right;
        } binary;

        /* AST_UNARY_EXPR */
        struct {
            token_kind_t op;
            ast_node_t *operand;
        } unary;

        /* AST_ASSIGN_EXPR */
        struct {
            ast_node_t *left;
            ast_node_t *right;
        } assign;

        /* AST_IDENT_EXPR */
        struct {
            hst_symid_t sym_id;
            hst_handle_t handle;
        } ident;

        /* AST_LITERAL_EXPR */
        struct {
            uint32_t type_id;
            int64_t int_val;
            double float_val;
        } literal;

        /* AST_CALL_EXPR */
        struct {
            hst_symid_t callee_sym_id;
            ast_node_list_t *args;
        } call;

        /* AST_MEMBER_EXPR */
        struct {
            ast_node_t *target;
            hst_symid_t member_sym_id;
            bool is_arrow;
        } member;
    } data;
};

typedef struct {
    lexer_t lexer;
    token_t current_tok;
    hst_table_t *table;
    hst_pool_t *ast_pool;
    bool has_error;
    char error_msg[256];
} parser_t;

void parser_init(parser_t *parser, const char *source, size_t length, hst_table_t *table, hst_pool_t *ast_pool);
ast_node_t *parser_parse_program(parser_t *parser);

#ifdef __cplusplus
}
#endif

#endif /* COMPILER_PARSER_H */
