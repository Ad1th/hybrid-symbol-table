#include "semantic.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void semantic_analyser_init(semantic_analyser_t *sa, hst_table_t *table, hst_pool_t *pool) {
    if (!sa) return;
    sa->table = table;
    sa->pool = pool;
    sa->diagnostics = NULL;
    sa->error_count = 0;
    sa->warning_count = 0;
    sa->current_frame_offset = 0;
}

static void emit_diag(semantic_analyser_t *sa, diag_severity_t sev, uint32_t line, uint32_t col, const char *msg) {
    diag_msg_t *d = (diag_msg_t *)hst_pool_alloc_zeroed(sa->pool, sizeof(diag_msg_t), 8);
    if (!d) return;

    d->severity = sev;
    d->line = line;
    d->col = col;
    strncpy(d->message, msg, sizeof(d->message) - 1);
    d->next = sa->diagnostics;
    sa->diagnostics = d;

    if (sev == DIAG_ERROR) {
        sa->error_count++;
    } else {
        sa->warning_count++;
    }
}

static void analyse_node(semantic_analyser_t *sa, ast_node_t *node);

static void analyse_expr(semantic_analyser_t *sa, ast_node_t *expr) {
    if (!expr) return;

    switch (expr->kind) {
        case AST_IDENT_EXPR: {
            hst_symid_t sym_id = expr->data.ident.sym_id;
            hst_handle_t handle = HST_HANDLE_INVALID;
            hst_status_t st = hst_lookup_with_flags(sa->table, sym_id, HST_FLAG_NS_ORDINARY, &handle);
            if (st != HST_OK) {
                hst_string_view_t name = hst_get_string(sa->table, sym_id);
                char buf[256];
                snprintf(buf, sizeof(buf), "Use of undeclared identifier '%.*s'",
                         (int)name.length, name.data ? name.data : "?");
                emit_diag(sa, DIAG_ERROR, expr->line, expr->col, buf);
            } else {
                expr->data.ident.handle = handle;
                hst_symbol_record_t *rec = hst_get_record_mut(sa->table, handle);
                if (rec) {
                    rec->flags |= HST_FLAG_REFERENCED;
                }
            }
            break;
        }
        case AST_LITERAL_EXPR:
            break;
        case AST_BINARY_EXPR:
            analyse_expr(sa, expr->data.binary.left);
            analyse_expr(sa, expr->data.binary.right);
            break;
        case AST_UNARY_EXPR:
            analyse_expr(sa, expr->data.unary.operand);
            break;
        case AST_ASSIGN_EXPR:
            analyse_expr(sa, expr->data.assign.left);
            analyse_expr(sa, expr->data.assign.right);
            break;
        case AST_CALL_EXPR: {
            hst_symid_t sym_id = expr->data.call.callee_sym_id;
            if (sym_id != HST_SYMID_INVALID) {
                hst_handle_t handle = HST_HANDLE_INVALID;
                hst_status_t st = hst_lookup_with_flags(sa->table, sym_id, HST_FLAG_NS_ORDINARY, &handle);
                if (st != HST_OK) {
                    hst_string_view_t name = hst_get_string(sa->table, sym_id);
                    char buf[256];
                    snprintf(buf, sizeof(buf), "Implicit declaration of function '%.*s'",
                             (int)name.length, name.data ? name.data : "?");
                    emit_diag(sa, DIAG_WARNING, expr->line, expr->col, buf);
                }
            }
            for (ast_node_list_t *arg = expr->data.call.args; arg != NULL; arg = arg->next) {
                analyse_expr(sa, arg->node);
            }
            break;
        }
        case AST_MEMBER_EXPR:
            analyse_expr(sa, expr->data.member.target);
            break;
        default:
            break;
    }
}

static void analyse_node(semantic_analyser_t *sa, ast_node_t *node) {
    if (!node) return;

    switch (node->kind) {
        case AST_PROGRAM: {
            for (ast_node_list_t *item = node->data.program.declarations; item != NULL; item = item->next) {
                analyse_node(sa, item->node);
            }
            break;
        }
        case AST_VAR_DECL: {
            hst_symid_t sym_id = node->data.var_decl.sym_id;
            uint16_t flags = node->data.var_decl.flags;
            if ((flags & HST_FLAG_NS_MASK) == 0) {
                flags |= HST_FLAG_NS_ORDINARY;
            }
            flags |= HST_FLAG_KIND_VAR;

            hst_symbol_attrs_t attrs;
            attrs.type_id = node->data.var_decl.type_id;
            attrs.offset = sa->current_frame_offset;
            attrs.flags = flags;
            attrs.src_line = (uint16_t)node->line;
            attrs.src_col = (uint16_t)node->col;

            hst_handle_t handle = HST_HANDLE_INVALID;
            hst_status_t st = hst_insert(sa->table, sym_id, &attrs, &handle);
            if (st == HST_REDECLARED) {
                hst_string_view_t name = hst_get_string(sa->table, sym_id);
                char buf[256];
                snprintf(buf, sizeof(buf), "Redeclaration of identifier '%.*s' in the same scope",
                         (int)name.length, name.data ? name.data : "?");
                emit_diag(sa, DIAG_ERROR, node->line, node->col, buf);
            } else if (st == HST_OK) {
                sa->current_frame_offset += 4;
            }

            if (node->data.var_decl.init_expr) {
                analyse_expr(sa, node->data.var_decl.init_expr);
            }
            break;
        }
        case AST_STRUCT_DECL: {
            hst_symid_t tag_id = node->data.struct_decl.tag_sym_id;
            if (tag_id != HST_SYMID_INVALID) {
                hst_symbol_attrs_t attrs;
                attrs.type_id = HST_TYPE_ID_STRUCT;
                attrs.offset = 0;
                attrs.flags = HST_FLAG_NS_TAG | HST_FLAG_KIND_TAG;
                attrs.src_line = (uint16_t)node->line;
                attrs.src_col = (uint16_t)node->col;

                hst_handle_t handle = HST_HANDLE_INVALID;
                hst_status_t st = hst_insert(sa->table, tag_id, &attrs, &handle);
                if (st == HST_REDECLARED) {
                    hst_string_view_t name = hst_get_string(sa->table, tag_id);
                    char buf[256];
                    snprintf(buf, sizeof(buf), "Redefinition of struct '%.*s'",
                             (int)name.length, name.data ? name.data : "?");
                    emit_diag(sa, DIAG_ERROR, node->line, node->col, buf);
                }
            }

            /* Struct member scope */
            hst_scope_id_t mem_sid;
            hst_enter_scope(sa->table, &mem_sid);
            uint32_t mem_offset = 0;

            for (ast_node_list_t *item = node->data.struct_decl.members; item != NULL; item = item->next) {
                ast_node_t *mem = item->node;
                if (mem && mem->kind == AST_VAR_DECL) {
                    hst_symbol_attrs_t m_attrs;
                    m_attrs.type_id = mem->data.var_decl.type_id;
                    m_attrs.offset = mem_offset;
                    m_attrs.flags = HST_FLAG_NS_MEMBER | HST_FLAG_KIND_MEMBER;
                    m_attrs.src_line = (uint16_t)mem->line;
                    m_attrs.src_col = (uint16_t)mem->col;

                    hst_handle_t m_handle = HST_HANDLE_INVALID;
                    hst_insert(sa->table, mem->data.var_decl.sym_id, &m_attrs, &m_handle);
                    mem_offset += 4;
                }
            }
            hst_exit_scope(sa->table);
            break;
        }
        case AST_FUNC_DECL: {
            hst_symid_t func_id = node->data.func_decl.sym_id;
            hst_symbol_attrs_t attrs;
            attrs.type_id = node->data.func_decl.return_type_id;
            attrs.offset = 0;
            attrs.flags = HST_FLAG_NS_ORDINARY | HST_FLAG_KIND_FUNC;
            attrs.src_line = (uint16_t)node->line;
            attrs.src_col = (uint16_t)node->col;

            hst_handle_t handle = HST_HANDLE_INVALID;
            hst_insert(sa->table, func_id, &attrs, &handle);

            if (node->data.func_decl.body) {
                /* Enter function scope */
                hst_scope_id_t func_sid;
                hst_enter_scope(sa->table, &func_sid);
                uint32_t prev_offset = sa->current_frame_offset;
                sa->current_frame_offset = 0;

                /* Parameters */
                for (ast_node_list_t *param = node->data.func_decl.params; param != NULL; param = param->next) {
                    ast_node_t *p_node = param->node;
                    if (p_node && p_node->kind == AST_VAR_DECL && p_node->data.var_decl.sym_id != HST_SYMID_INVALID) {
                        hst_symbol_attrs_t p_attrs;
                        p_attrs.type_id = p_node->data.var_decl.type_id;
                        p_attrs.offset = sa->current_frame_offset;
                        p_attrs.flags = HST_FLAG_NS_ORDINARY | HST_FLAG_KIND_PARAM;
                        p_attrs.src_line = (uint16_t)p_node->line;
                        p_attrs.src_col = (uint16_t)p_node->col;

                        hst_handle_t p_handle = HST_HANDLE_INVALID;
                        hst_status_t p_st = hst_insert(sa->table, p_node->data.var_decl.sym_id, &p_attrs, &p_handle);
                        if (p_st == HST_REDECLARED) {
                            hst_string_view_t name = hst_get_string(sa->table, p_node->data.var_decl.sym_id);
                            char buf[256];
                            snprintf(buf, sizeof(buf), "Redefinition of parameter '%.*s'",
                                     (int)name.length, name.data ? name.data : "?");
                            emit_diag(sa, DIAG_ERROR, p_node->line, p_node->col, buf);
                        } else {
                            sa->current_frame_offset += 4;
                        }
                    }
                }

                /* Body statements (without opening a redundant block scope) */
                ast_node_t *body_block = node->data.func_decl.body;
                if (body_block && body_block->kind == AST_BLOCK) {
                    for (ast_node_list_t *stmt = body_block->data.block.stmts; stmt != NULL; stmt = stmt->next) {
                        analyse_node(sa, stmt->node);
                    }
                }

                hst_exit_scope(sa->table);
                sa->current_frame_offset = prev_offset;
            }
            break;
        }
        case AST_BLOCK: {
            hst_scope_id_t sid;
            hst_enter_scope(sa->table, &sid);
            node->data.block.scope_id = sid;

            for (ast_node_list_t *stmt = node->data.block.stmts; stmt != NULL; stmt = stmt->next) {
                analyse_node(sa, stmt->node);
            }

            hst_exit_scope(sa->table);
            break;
        }
        case AST_IF:
            analyse_expr(sa, node->data.if_stmt.cond);
            analyse_node(sa, node->data.if_stmt.then_branch);
            if (node->data.if_stmt.else_branch) {
                analyse_node(sa, node->data.if_stmt.else_branch);
            }
            break;
        case AST_WHILE:
            analyse_expr(sa, node->data.while_stmt.cond);
            analyse_node(sa, node->data.while_stmt.body);
            break;
        case AST_FOR:
            if (node->data.for_stmt.init) {
                analyse_node(sa, node->data.for_stmt.init);
            }
            if (node->data.for_stmt.cond) {
                analyse_expr(sa, node->data.for_stmt.cond);
            }
            if (node->data.for_stmt.step) {
                analyse_expr(sa, node->data.for_stmt.step);
            }
            analyse_node(sa, node->data.for_stmt.body);
            break;
        case AST_RETURN:
            if (node->data.return_stmt.expr) {
                analyse_expr(sa, node->data.return_stmt.expr);
            }
            break;
        case AST_EXPR_STMT:
            if (node->data.expr_stmt.expr) {
                analyse_expr(sa, node->data.expr_stmt.expr);
            }
            break;
        default:
            break;
    }
}

bool semantic_analyse(semantic_analyser_t *sa, ast_node_t *ast) {
    if (!sa || !ast) return false;
    analyse_node(sa, ast);
    return sa->error_count == 0;
}

void semantic_print_diagnostics(const semantic_analyser_t *sa, FILE *stream) {
    if (!sa) return;
    if (!stream) stream = stderr;

    for (const diag_msg_t *d = sa->diagnostics; d != NULL; d = d->next) {
        fprintf(stream, "%s: [%u:%u] %s\n",
                d->severity == DIAG_ERROR ? "ERROR" : "WARNING",
                d->line, d->col, d->message);
    }
}
