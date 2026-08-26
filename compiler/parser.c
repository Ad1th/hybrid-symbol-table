#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ast_node_t *parse_declaration_or_function(parser_t *parser);
static ast_node_t *parse_statement(parser_t *parser);
static ast_node_t *parse_block(parser_t *parser);
static ast_node_t *parse_expression(parser_t *parser);
static ast_node_t *parse_assignment(parser_t *parser);

static void advance(parser_t *parser) {
    parser->current_tok = lexer_next_token(&parser->lexer);
}

static bool check(const parser_t *parser, token_kind_t kind) {
    return parser->current_tok.kind == kind;
}

static bool match(parser_t *parser, token_kind_t kind) {
    if (check(parser, kind)) {
        advance(parser);
        return true;
    }
    return false;
}

static void error(parser_t *parser, const char *msg) {
    if (!parser->has_error) {
        parser->has_error = true;
        snprintf(parser->error_msg, sizeof(parser->error_msg),
                 "Parse error at line %u, col %u: %s (got %s)",
                 parser->current_tok.line, parser->current_tok.col,
                 msg, token_kind_to_string(parser->current_tok.kind));
    }
}

static ast_node_t *alloc_node(parser_t *parser, ast_kind_t kind, uint32_t line, uint32_t col) {
    ast_node_t *node = (ast_node_t *)hst_pool_alloc_zeroed(parser->ast_pool, sizeof(ast_node_t), 8);
    if (node) {
        node->kind = kind;
        node->line = line;
        node->col = col;
    }
    return node;
}

static ast_node_list_t *alloc_list_node(parser_t *parser, ast_node_t *item) {
    ast_node_list_t *list = (ast_node_list_t *)hst_pool_alloc_zeroed(parser->ast_pool, sizeof(ast_node_list_t), 8);
    if (list) {
        list->node = item;
        list->next = NULL;
    }
    return list;
}

void parser_init(parser_t *parser, const char *source, size_t length, hst_table_t *table, hst_pool_t *ast_pool) {
    if (!parser) return;
    lexer_init(&parser->lexer, source, length, table);
    parser->table = table;
    parser->ast_pool = ast_pool;
    parser->has_error = false;
    parser->error_msg[0] = '\0';
    advance(parser);
}

static bool is_type_specifier(token_kind_t kind) {
    return kind == TOK_INT || kind == TOK_CHAR || kind == TOK_FLOAT ||
           kind == TOK_VOID || kind == TOK_STRUCT || kind == TOK_STATIC ||
           kind == TOK_EXTERN || kind == TOK_TYPEDEF;
}

static uint32_t parse_type(parser_t *parser, uint16_t *out_flags, hst_symid_t *out_struct_tag) {
    uint16_t flags = HST_FLAG_NS_ORDINARY;
    uint32_t type_id = HST_TYPE_ID_INT;
    if (out_struct_tag) *out_struct_tag = HST_SYMID_INVALID;

    /* Storage class */
    if (match(parser, TOK_STATIC)) {
        flags |= HST_FLAG_SC_STATIC;
    } else if (match(parser, TOK_EXTERN)) {
        flags |= HST_FLAG_SC_EXTERN;
    } else if (match(parser, TOK_TYPEDEF)) {
        flags |= HST_FLAG_SC_TYPEDEF;
    } else {
        flags |= HST_FLAG_SC_AUTO;
    }

    if (match(parser, TOK_INT)) {
        type_id = HST_TYPE_ID_INT;
    } else if (match(parser, TOK_CHAR)) {
        type_id = HST_TYPE_ID_CHAR;
    } else if (match(parser, TOK_FLOAT)) {
        type_id = HST_TYPE_ID_FLOAT;
    } else if (match(parser, TOK_VOID)) {
        type_id = HST_TYPE_ID_VOID;
    } else if (match(parser, TOK_STRUCT)) {
        type_id = HST_TYPE_ID_STRUCT;
        if (check(parser, TOK_IDENT)) {
            if (out_struct_tag) *out_struct_tag = parser->current_tok.sym_id;
            advance(parser);
        }
    }

    /* Pointer level */
    while (match(parser, TOK_STAR)) {
        type_id += HST_TYPE_ID_PTR;
    }

    if (out_flags) *out_flags = flags;
    return type_id;
}

/* Primary Expression */
static ast_node_t *parse_primary(parser_t *parser) {
    uint32_t line = parser->current_tok.line;
    uint32_t col = parser->current_tok.col;

    if (check(parser, TOK_INT_LIT)) {
        ast_node_t *node = alloc_node(parser, AST_LITERAL_EXPR, line, col);
        node->data.literal.type_id = HST_TYPE_ID_INT;
        node->data.literal.int_val = parser->current_tok.int_val;
        advance(parser);
        return node;
    }
    if (check(parser, TOK_FLOAT_LIT)) {
        ast_node_t *node = alloc_node(parser, AST_LITERAL_EXPR, line, col);
        node->data.literal.type_id = HST_TYPE_ID_FLOAT;
        node->data.literal.float_val = parser->current_tok.float_val;
        advance(parser);
        return node;
    }
    if (check(parser, TOK_CHAR_LIT)) {
        ast_node_t *node = alloc_node(parser, AST_LITERAL_EXPR, line, col);
        node->data.literal.type_id = HST_TYPE_ID_CHAR;
        node->data.literal.int_val = parser->current_tok.int_val;
        advance(parser);
        return node;
    }
    if (check(parser, TOK_IDENT)) {
        ast_node_t *node = alloc_node(parser, AST_IDENT_EXPR, line, col);
        node->data.ident.sym_id = parser->current_tok.sym_id;
        node->data.ident.handle = HST_HANDLE_INVALID;
        advance(parser);
        return node;
    }
    if (match(parser, TOK_LPAREN)) {
        ast_node_t *expr = parse_expression(parser);
        if (!match(parser, TOK_RPAREN)) {
            error(parser, "Expected ')' after expression");
        }
        return expr;
    }

    error(parser, "Expected primary expression");
    advance(parser);
    return NULL;
}

/* Postfix Expression */
static ast_node_t *parse_postfix(parser_t *parser) {
    ast_node_t *expr = parse_primary(parser);
    if (!expr) return NULL;

    while (true) {
        uint32_t line = parser->current_tok.line;
        uint32_t col = parser->current_tok.col;

        if (match(parser, TOK_LPAREN)) {
            /* Function call */
            ast_node_t *call_node = alloc_node(parser, AST_CALL_EXPR, line, col);
            call_node->data.call.callee_sym_id = (expr->kind == AST_IDENT_EXPR) ? expr->data.ident.sym_id : HST_SYMID_INVALID;
            call_node->data.call.args = NULL;
            ast_node_list_t **tail = &call_node->data.call.args;

            if (!check(parser, TOK_RPAREN)) {
                do {
                    ast_node_t *arg = parse_assignment(parser);
                    *tail = alloc_list_node(parser, arg);
                    if (*tail) tail = &((*tail)->next);
                } while (match(parser, TOK_COMMA));
            }
            if (!match(parser, TOK_RPAREN)) {
                error(parser, "Expected ')' in function call");
            }
            expr = call_node;
        } else if (match(parser, TOK_DOT)) {
            /* Member access . */
            if (!check(parser, TOK_IDENT)) {
                error(parser, "Expected identifier after '.'");
            }
            ast_node_t *member_node = alloc_node(parser, AST_MEMBER_EXPR, line, col);
            member_node->data.member.target = expr;
            member_node->data.member.member_sym_id = parser->current_tok.sym_id;
            member_node->data.member.is_arrow = false;
            advance(parser);
            expr = member_node;
        } else if (match(parser, TOK_ARROW)) {
            /* Member access -> */
            if (!check(parser, TOK_IDENT)) {
                error(parser, "Expected identifier after '->'");
            }
            ast_node_t *member_node = alloc_node(parser, AST_MEMBER_EXPR, line, col);
            member_node->data.member.target = expr;
            member_node->data.member.member_sym_id = parser->current_tok.sym_id;
            member_node->data.member.is_arrow = true;
            advance(parser);
            expr = member_node;
        } else {
            break;
        }
    }
    return expr;
}

/* Unary Expression */
static ast_node_t *parse_unary(parser_t *parser) {
    uint32_t line = parser->current_tok.line;
    uint32_t col = parser->current_tok.col;

    if (check(parser, TOK_MINUS) || check(parser, TOK_BANG) ||
        check(parser, TOK_STAR) || check(parser, TOK_AMP)) {
        token_kind_t op = parser->current_tok.kind;
        advance(parser);
        ast_node_t *operand = parse_unary(parser);
        ast_node_t *node = alloc_node(parser, AST_UNARY_EXPR, line, col);
        node->data.unary.op = op;
        node->data.unary.operand = operand;
        return node;
    }
    return parse_postfix(parser);
}

/* Multiplicative Expression */
static ast_node_t *parse_multiplicative(parser_t *parser) {
    ast_node_t *expr = parse_unary(parser);
    while (check(parser, TOK_STAR) || check(parser, TOK_SLASH) || check(parser, TOK_PERCENT)) {
        token_kind_t op = parser->current_tok.kind;
        uint32_t line = parser->current_tok.line;
        uint32_t col = parser->current_tok.col;
        advance(parser);
        ast_node_t *right = parse_unary(parser);
        ast_node_t *bin = alloc_node(parser, AST_BINARY_EXPR, line, col);
        bin->data.binary.op = op;
        bin->data.binary.left = expr;
        bin->data.binary.right = right;
        expr = bin;
    }
    return expr;
}

/* Additive Expression */
static ast_node_t *parse_additive(parser_t *parser) {
    ast_node_t *expr = parse_multiplicative(parser);
    while (check(parser, TOK_PLUS) || check(parser, TOK_MINUS)) {
        token_kind_t op = parser->current_tok.kind;
        uint32_t line = parser->current_tok.line;
        uint32_t col = parser->current_tok.col;
        advance(parser);
        ast_node_t *right = parse_multiplicative(parser);
        ast_node_t *bin = alloc_node(parser, AST_BINARY_EXPR, line, col);
        bin->data.binary.op = op;
        bin->data.binary.left = expr;
        bin->data.binary.right = right;
        expr = bin;
    }
    return expr;
}

/* Relational Expression */
static ast_node_t *parse_relational(parser_t *parser) {
    ast_node_t *expr = parse_additive(parser);
    while (check(parser, TOK_LT) || check(parser, TOK_LTE) || check(parser, TOK_GT) || check(parser, TOK_GTE)) {
        token_kind_t op = parser->current_tok.kind;
        uint32_t line = parser->current_tok.line;
        uint32_t col = parser->current_tok.col;
        advance(parser);
        ast_node_t *right = parse_additive(parser);
        ast_node_t *bin = alloc_node(parser, AST_BINARY_EXPR, line, col);
        bin->data.binary.op = op;
        bin->data.binary.left = expr;
        bin->data.binary.right = right;
        expr = bin;
    }
    return expr;
}

/* Equality Expression */
static ast_node_t *parse_equality(parser_t *parser) {
    ast_node_t *expr = parse_relational(parser);
    while (check(parser, TOK_EQ) || check(parser, TOK_NEQ)) {
        token_kind_t op = parser->current_tok.kind;
        uint32_t line = parser->current_tok.line;
        uint32_t col = parser->current_tok.col;
        advance(parser);
        ast_node_t *right = parse_relational(parser);
        ast_node_t *bin = alloc_node(parser, AST_BINARY_EXPR, line, col);
        bin->data.binary.op = op;
        bin->data.binary.left = expr;
        bin->data.binary.right = right;
        expr = bin;
    }
    return expr;
}

/* Logical AND Expression */
static ast_node_t *parse_logical_and(parser_t *parser) {
    ast_node_t *expr = parse_equality(parser);
    while (check(parser, TOK_AND)) {
        uint32_t line = parser->current_tok.line;
        uint32_t col = parser->current_tok.col;
        advance(parser);
        ast_node_t *right = parse_equality(parser);
        ast_node_t *bin = alloc_node(parser, AST_BINARY_EXPR, line, col);
        bin->data.binary.op = TOK_AND;
        bin->data.binary.left = expr;
        bin->data.binary.right = right;
        expr = bin;
    }
    return expr;
}

/* Logical OR Expression */
static ast_node_t *parse_logical_or(parser_t *parser) {
    ast_node_t *expr = parse_logical_and(parser);
    while (check(parser, TOK_OR)) {
        uint32_t line = parser->current_tok.line;
        uint32_t col = parser->current_tok.col;
        advance(parser);
        ast_node_t *right = parse_logical_and(parser);
        ast_node_t *bin = alloc_node(parser, AST_BINARY_EXPR, line, col);
        bin->data.binary.op = TOK_OR;
        bin->data.binary.left = expr;
        bin->data.binary.right = right;
        expr = bin;
    }
    return expr;
}

/* Assignment Expression */
static ast_node_t *parse_assignment(parser_t *parser) {
    ast_node_t *expr = parse_logical_or(parser);
    if (match(parser, TOK_ASSIGN)) {
        uint32_t line = parser->current_tok.line;
        uint32_t col = parser->current_tok.col;
        ast_node_t *val = parse_assignment(parser);
        ast_node_t *node = alloc_node(parser, AST_ASSIGN_EXPR, line, col);
        node->data.assign.left = expr;
        node->data.assign.right = val;
        return node;
    }
    return expr;
}

static ast_node_t *parse_expression(parser_t *parser) {
    return parse_assignment(parser);
}

/* Block Statement */
static ast_node_t *parse_block(parser_t *parser) {
    uint32_t line = parser->current_tok.line;
    uint32_t col = parser->current_tok.col;

    if (!match(parser, TOK_LBRACE)) {
        error(parser, "Expected '{'");
        return NULL;
    }

    ast_node_t *block = alloc_node(parser, AST_BLOCK, line, col);
    block->data.block.stmts = NULL;
    block->data.block.scope_id = HST_SCOPE_ID_INVALID;
    ast_node_list_t **tail = &block->data.block.stmts;

    while (!check(parser, TOK_RBRACE) && !check(parser, TOK_EOF)) {
        ast_node_t *stmt = parse_statement(parser);
        if (stmt) {
            *tail = alloc_list_node(parser, stmt);
            if (*tail) tail = &((*tail)->next);
        }
    }

    if (!match(parser, TOK_RBRACE)) {
        error(parser, "Expected '}' at end of block");
    }
    return block;
}

/* Statement */
static ast_node_t *parse_statement(parser_t *parser) {
    uint32_t line = parser->current_tok.line;
    uint32_t col = parser->current_tok.col;

    if (check(parser, TOK_LBRACE)) {
        return parse_block(parser);
    }

    if (is_type_specifier(parser->current_tok.kind)) {
        return parse_declaration_or_function(parser);
    }

    if (match(parser, TOK_IF)) {
        if (!match(parser, TOK_LPAREN)) error(parser, "Expected '(' after 'if'");
        ast_node_t *cond = parse_expression(parser);
        if (!match(parser, TOK_RPAREN)) error(parser, "Expected ')' after if condition");
        ast_node_t *then_branch = parse_statement(parser);
        ast_node_t *else_branch = NULL;
        if (match(parser, TOK_ELSE)) {
            else_branch = parse_statement(parser);
        }
        ast_node_t *node = alloc_node(parser, AST_IF, line, col);
        node->data.if_stmt.cond = cond;
        node->data.if_stmt.then_branch = then_branch;
        node->data.if_stmt.else_branch = else_branch;
        return node;
    }

    if (match(parser, TOK_WHILE)) {
        if (!match(parser, TOK_LPAREN)) error(parser, "Expected '(' after 'while'");
        ast_node_t *cond = parse_expression(parser);
        if (!match(parser, TOK_RPAREN)) error(parser, "Expected ')' after while condition");
        ast_node_t *body = parse_statement(parser);
        ast_node_t *node = alloc_node(parser, AST_WHILE, line, col);
        node->data.while_stmt.cond = cond;
        node->data.while_stmt.body = body;
        return node;
    }

    if (match(parser, TOK_FOR)) {
        if (!match(parser, TOK_LPAREN)) error(parser, "Expected '(' after 'for'");
        ast_node_t *init = NULL;
        if (!check(parser, TOK_SEMICOLON)) {
            if (is_type_specifier(parser->current_tok.kind)) {
                init = parse_declaration_or_function(parser);
            } else {
                init = parse_expression(parser);
                match(parser, TOK_SEMICOLON);
            }
        } else {
            advance(parser);
        }

        ast_node_t *cond = NULL;
        if (!check(parser, TOK_SEMICOLON)) {
            cond = parse_expression(parser);
        }
        match(parser, TOK_SEMICOLON);

        ast_node_t *step = NULL;
        if (!check(parser, TOK_RPAREN)) {
            step = parse_expression(parser);
        }
        if (!match(parser, TOK_RPAREN)) error(parser, "Expected ')' after for header");

        ast_node_t *body = parse_statement(parser);
        ast_node_t *node = alloc_node(parser, AST_FOR, line, col);
        node->data.for_stmt.init = init;
        node->data.for_stmt.cond = cond;
        node->data.for_stmt.step = step;
        node->data.for_stmt.body = body;
        return node;
    }

    if (match(parser, TOK_RETURN)) {
        ast_node_t *expr = NULL;
        if (!check(parser, TOK_SEMICOLON)) {
            expr = parse_expression(parser);
        }
        match(parser, TOK_SEMICOLON);
        ast_node_t *node = alloc_node(parser, AST_RETURN, line, col);
        node->data.return_stmt.expr = expr;
        return node;
    }

    /* Expression statement */
    ast_node_t *expr = parse_expression(parser);
    match(parser, TOK_SEMICOLON);
    ast_node_t *node = alloc_node(parser, AST_EXPR_STMT, line, col);
    node->data.expr_stmt.expr = expr;
    return node;
}

/* Declaration or Function Definition */
static ast_node_t *parse_declaration_or_function(parser_t *parser) {
    uint32_t line = parser->current_tok.line;
    uint32_t col = parser->current_tok.col;
    uint16_t flags = 0;
    hst_symid_t struct_tag = HST_SYMID_INVALID;

    /* Check for struct definition */
    if (check(parser, TOK_STRUCT)) {
        advance(parser);
        if (check(parser, TOK_IDENT)) {
            struct_tag = parser->current_tok.sym_id;
            advance(parser);
        }
        if (match(parser, TOK_LBRACE)) {
            ast_node_t *struct_node = alloc_node(parser, AST_STRUCT_DECL, line, col);
            struct_node->data.struct_decl.tag_sym_id = struct_tag;
            struct_node->data.struct_decl.members = NULL;
            ast_node_list_t **tail = &struct_node->data.struct_decl.members;

            while (!check(parser, TOK_RBRACE) && !check(parser, TOK_EOF)) {
                uint16_t mem_flags = HST_FLAG_NS_MEMBER;
                uint32_t mem_type = parse_type(parser, &mem_flags, NULL);
                if (check(parser, TOK_IDENT)) {
                    ast_node_t *mem = alloc_node(parser, AST_VAR_DECL, parser->current_tok.line, parser->current_tok.col);
                    mem->data.var_decl.type_id = mem_type;
                    mem->data.var_decl.sym_id = parser->current_tok.sym_id;
                    mem->data.var_decl.flags = HST_FLAG_NS_MEMBER;
                    mem->data.var_decl.init_expr = NULL;
                    advance(parser);
                    match(parser, TOK_SEMICOLON);
                    *tail = alloc_list_node(parser, mem);
                    if (*tail) tail = &((*tail)->next);
                } else {
                    advance(parser);
                }
            }
            match(parser, TOK_RBRACE);
            match(parser, TOK_SEMICOLON);
            return struct_node;
        }
    }

    /* Regular type */
    uint32_t type_id = parse_type(parser, &flags, &struct_tag);

    if (!check(parser, TOK_IDENT)) {
        match(parser, TOK_SEMICOLON);
        return NULL;
    }

    hst_symid_t sym_id = parser->current_tok.sym_id;
    advance(parser);

    /* Function definition or declaration */
    if (match(parser, TOK_LPAREN)) {
        ast_node_t *func_node = alloc_node(parser, AST_FUNC_DECL, line, col);
        func_node->data.func_decl.return_type_id = type_id;
        func_node->data.func_decl.sym_id = sym_id;
        func_node->data.func_decl.params = NULL;
        ast_node_list_t **param_tail = &func_node->data.func_decl.params;

        if (!check(parser, TOK_RPAREN)) {
            do {
                if (match(parser, TOK_VOID) && check(parser, TOK_RPAREN)) {
                    break;
                }
                uint16_t p_flags = HST_FLAG_NS_ORDINARY;
                uint32_t p_type = parse_type(parser, &p_flags, NULL);
                hst_symid_t p_sym = HST_SYMID_INVALID;
                if (check(parser, TOK_IDENT)) {
                    p_sym = parser->current_tok.sym_id;
                    advance(parser);
                }
                ast_node_t *p_node = alloc_node(parser, AST_VAR_DECL, line, col);
                p_node->data.var_decl.type_id = p_type;
                p_node->data.var_decl.sym_id = p_sym;
                p_node->data.var_decl.flags = HST_FLAG_NS_ORDINARY;
                p_node->data.var_decl.init_expr = NULL;
                *param_tail = alloc_list_node(parser, p_node);
                if (*param_tail) param_tail = &((*param_tail)->next);
            } while (match(parser, TOK_COMMA));
        }
        if (!match(parser, TOK_RPAREN)) {
            error(parser, "Expected ')' after parameter list");
        }

        if (check(parser, TOK_LBRACE)) {
            func_node->data.func_decl.body = parse_block(parser);
        } else {
            match(parser, TOK_SEMICOLON);
            func_node->data.func_decl.body = NULL;
        }
        return func_node;
    }

    /* Variable declaration */
    ast_node_t *init_expr = NULL;
    if (match(parser, TOK_ASSIGN)) {
        init_expr = parse_expression(parser);
    }
    match(parser, TOK_SEMICOLON);

    ast_node_t *var_node = alloc_node(parser, AST_VAR_DECL, line, col);
    var_node->data.var_decl.type_id = type_id;
    var_node->data.var_decl.sym_id = sym_id;
    var_node->data.var_decl.flags = flags;
    var_node->data.var_decl.init_expr = init_expr;
    return var_node;
}

ast_node_t *parser_parse_program(parser_t *parser) {
    if (!parser) return NULL;

    ast_node_t *prog = alloc_node(parser, AST_PROGRAM, 1, 1);
    prog->data.program.declarations = NULL;
    ast_node_list_t **tail = &prog->data.program.declarations;

    while (!check(parser, TOK_EOF) && !parser->has_error) {
        ast_node_t *decl = parse_declaration_or_function(parser);
        if (decl) {
            *tail = alloc_list_node(parser, decl);
            if (*tail) tail = &((*tail)->next);
        }
    }

    return prog;
}
